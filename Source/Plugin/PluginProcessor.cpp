#include "PluginProcessor.h"
#include "../GUI/PluginEditor.h"

using namespace natura;

namespace
{
const juce::Identifier kExtra ("EXTRA");
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NaturaProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto& reg = ParamRegistry::get();
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (d.hidden()) continue;
        const juce::ParameterID id { juce::String (d.id), 1 };
        const auto name = juce::String::fromUTF8 (d.name.c_str());
        switch (d.kind)
        {
            case ParamKind::Float:
            {
                juce::NormalisableRange<float> range (d.minV, d.maxV, d.step, d.skewExponent(), d.symmetricSkew);
                const auto unit = juce::String (d.unit);
                auto attrs = juce::AudioParameterFloatAttributes().withLabel (unit)
                    .withStringFromValueFunction ([unit] (float v, int) {
                        const float a = std::abs (v);
                        const int dec = a >= 100.0f ? 0 : a >= 10.0f ? 1 : 2;
                        return juce::String (v, dec) + (unit.isNotEmpty() ? " " + unit : juce::String());
                    });
                layout.add (std::make_unique<juce::AudioParameterFloat> (id, name, range, d.defV, attrs));
                break;
            }
            case ParamKind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (id, name, d.defV >= 0.5f));
                break;
            case ParamKind::Choice:
            {
                juce::StringArray items; for (auto& c : d.choices) items.add (juce::String::fromUTF8 (c.c_str()));
                layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, items, (int) d.defV));
                break;
            }
        }
    }
    return layout;
}

NaturaProcessor::NaturaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NATURA", createLayout()),
      presets (apvts, [this] { return makeExtraState(); }, [this] (const juce::ValueTree& t) { restoreExtraState (t); })
{
    const auto& reg = ParamRegistry::get();
    params.assign ((size_t) reg.size(), nullptr);
    raw.assign ((size_t) reg.size(), nullptr);
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (d.hidden()) continue;
        params[(size_t) i] = apvts.getParameter (d.id);
        raw[(size_t) i] = apvts.getRawParameterValue (d.id);
    }
    for (auto& c : ccMap) c.store (-1);
    formats.registerBasicFormats();
    scopeData.assign ((size_t) scopeFifo.getTotalSize(), 0.0f);
    housekeeper.startThread (juce::Thread::Priority::low);
}

NaturaProcessor::~NaturaProcessor()
{
    housekeeper.signalThreadShouldExit();
    housekeeper.notify();
    housekeeper.stopThread (3000);
}

bool NaturaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void NaturaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentRate = sampleRate;
    synth.prepare (sampleRate, samplesPerBlock);
    prepared.store (true);
    midiEvents.clear();
    midiEvents.reserve (4096);
    setLatencySamples (0);   // spectral FX latency is compensated internally on their dry path only
}

//==============================================================================
void NaturaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0) return;

    // 1. host parameter values → engine snapshot (lock-free atomics)
    float* base = synth.snapshot().baseData();
    const auto& reg = ParamRegistry::get();
    for (size_t i = 0; i < raw.size(); ++i) base[i] = raw[i] != nullptr ? raw[i]->load (std::memory_order_relaxed) : reg.def ((int) i).defV;

    // 2. transport
    TransportInfo t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) { t.ppqAtBlockStart = *ppq; t.hasPpq = true; }
            t.isPlaying = pos->getIsPlaying();
            if (auto sig = pos->getTimeSignature()) { t.timeSigNumerator = sig->numerator; t.timeSigDenominator = sig->denominator; }
        }

    // 3. MIDI → engine events (+ MIDI learn)
    midiEvents.clear();
    for (const auto m : midi)
    {
        if (midiEvents.size() >= midiEvents.capacity()) break;   // never reallocate on the audio thread
        const auto msg = m.getMessage();
        MidiEvent e; e.sampleOffset = juce::jlimit (0, n - 1, m.samplePosition); e.channel = (uint8_t) juce::jlimit (1, 16, msg.getChannel());
        if (msg.isNoteOn()) { e.type = MidiEvent::Type::NoteOn; e.number = (uint8_t) msg.getNoteNumber(); e.value = msg.getFloatVelocity(); }
        else if (msg.isNoteOff()) { e.type = MidiEvent::Type::NoteOff; e.number = (uint8_t) msg.getNoteNumber(); }
        else if (msg.isController())
        {
            const int cc = msg.getControllerNumber();
            const float v = (float) msg.getControllerValue() / 127.0f;
            e.type = MidiEvent::Type::Controller; e.number = (uint8_t) cc; e.value = v;
            const int learn = learnTarget.load();
            if (learn >= 0 && cc != 64 && cc < 120)
            {
                for (auto& c : ccMap) if (c.load() == learn) c.store (-1);
                ccMap[(size_t) cc].store (learn); learnTarget.store (-1); learnMapChanged.store (true);
            }
            const int target = ccMap[(size_t) juce::jlimit (0, 127, cc)].load();
            if (target >= 0)
            {
                int s1, n1, s2, n2; learnFifo.prepareToWrite (1, s1, n1, s2, n2);
                if (n1 > 0) learnQueue[(size_t) s1] = { target, v }; else if (n2 > 0) learnQueue[(size_t) s2] = { target, v };
                learnFifo.finishedWrite (n1 + n2);
            }
        }
        else if (msg.isPitchWheel()) { e.type = MidiEvent::Type::PitchBend; e.value = (float) (msg.getPitchWheelValue() - 8192) / 8192.0f; }
        else if (msg.isChannelPressure()) { e.type = MidiEvent::Type::ChannelPressure; e.value = (float) msg.getChannelPressureValue() / 127.0f; }
        else if (msg.isAftertouch()) { e.type = MidiEvent::Type::PolyPressure; e.number = (uint8_t) msg.getNoteNumber(); e.value = (float) msg.getAfterTouchValue() / 127.0f; }
        else continue;
        midiEvents.push_back (e);
    }

    // 4. render
    buffer.clear();
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    if (r != nullptr) synth.process (l, r, n, midiEvents.data(), (int) midiEvents.size(), t);
    else
    {   // mono output: render stereo into a stack chunk and fold down
        float tmpL[256], tmpR[256];
        for (int pos = 0; pos < n; pos += 256)
        {
            const int c = std::min (256, n - pos);
            int first = 0; while (first < (int) midiEvents.size() && midiEvents[(size_t) first].sampleOffset < pos) ++first;
            int last = first; while (last < (int) midiEvents.size() && midiEvents[(size_t) last].sampleOffset < pos + c) { midiEvents[(size_t) last].sampleOffset -= pos; ++last; }
            synth.process (tmpL, tmpR, c, midiEvents.data() + first, last - first, t);
            for (int i = 0; i < c; ++i) l[pos + i] = 0.5f * (tmpL[i] + tmpR[i]);
            t.ppqAtBlockStart += c * t.bpm / 60.0 / currentRate;
        }
    }

    // 5. scope feed (mono sum) for the spectrum display
    {
        int s1, n1, s2, n2;
        scopeFifo.prepareToWrite (n, s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) scopeData[(size_t) (s1 + i)] = r ? 0.5f * (l[i] + r[i]) : l[i];
        for (int i = 0; i < n2; ++i) scopeData[(size_t) (s2 + i)] = r ? 0.5f * (l[n1 + i] + r[n1 + i]) : l[n1 + i];
        scopeFifo.finishedWrite (n1 + n2);
    }
}

int NaturaProcessor::readScope (float* dest, int maxSamples)
{
    int s1, n1, s2, n2;
    scopeFifo.prepareToRead (maxSamples, s1, n1, s2, n2);
    std::copy (scopeData.begin() + s1, scopeData.begin() + s1 + n1, dest);
    std::copy (scopeData.begin() + s2, scopeData.begin() + s2 + n2, dest + n1);
    scopeFifo.finishedRead (n1 + n2);
    return n1 + n2;
}

//==============================================================================
void NaturaProcessor::housekeeping()
{
    // MIDI learn values → host parameters (message thread)
    int s1, n1, s2, n2;
    learnFifo.prepareToRead (learnFifo.getNumReady(), s1, n1, s2, n2);
    auto apply = [this] (const std::pair<int, float>& q)
    {
        if (auto* p = param (q.first)) { p->beginChangeGesture(); p->setValueNotifyingHost (q.second); p->endChangeGesture(); }
    };
    for (int i = 0; i < n1; ++i) apply (learnQueue[(size_t) (s1 + i)]);
    for (int i = 0; i < n2; ++i) apply (learnQueue[(size_t) (s2 + i)]);
    learnFifo.finishedRead (n1 + n2);

    if (prepared.load()) synth.fxRack().space().serviceIR();     // procedural IR generation off the audio thread
    synth.sampleSlot().collect();           // free retired sample buffers

    const float morph = raw[(size_t) pid::global (pid::PresetMorph)]->load();
    if (std::abs (morph - lastMorph) > 1.0e-4f) { if (lastMorph >= 0.0f && hasMorphSlots()) applyMorph (morph); lastMorph = morph; }
}

void NaturaProcessor::setMorphSlot (int ab)
{
    auto s = presets.captureState();
    (ab == 0 ? morphA : morphB) = s;
}

void NaturaProcessor::applyMorph (float m)
{
    const auto pa = morphA.getChildWithName ("PARAMS"), pb = morphB.getChildWithName ("PARAMS");
    const auto& reg = ParamRegistry::get();
    const int morphIdx = pid::global (pid::PresetMorph);
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (d.hidden() || i == morphIdx || isLocked (i)) continue;
        auto* p = param (i);
        const juce::Identifier id (d.id);
        if (p == nullptr || ! pa.hasProperty (id) || ! pb.hasProperty (id)) continue;
        const float a = p->convertTo0to1 ((float) pa.getProperty (id)), b = p->convertTo0to1 ((float) pb.getProperty (id));
        const float v = d.kind == ParamKind::Float ? a + (b - a) * m : (m < 0.5f ? a : b);
        if (std::abs (v - p->getValue()) > 1.0e-5f) p->setValueNotifyingHost (v);
    }
}

void NaturaProcessor::clearMidiLearn (int paramIndex) noexcept
{
    for (auto& c : ccMap) if (c.load() == paramIndex) c.store (-1);
    learnMapChanged.store (true);
}

int NaturaProcessor::ccForParam (int paramIndex) const noexcept
{
    for (int c = 0; c < 128; ++c) if (ccMap[(size_t) c].load() == paramIndex) return c;
    return -1;
}

//==============================================================================
void NaturaProcessor::setEffectOrder (const std::array<int, kNumEffects>& order) { synth.fxRack().setOrder (order.data()); }
std::array<int, kNumEffects> NaturaProcessor::getEffectOrder() const
{
    std::array<int, kNumEffects> o {};
    for (int i = 0; i < kNumEffects; ++i) o[(size_t) i] = const_cast<NaturaProcessor*> (this)->synth.fxRack().orderAt (i);
    return o;
}

void NaturaProcessor::setMotionPoints (const std::vector<juce::Point<float>>& pts)
{
    float xs[kMotionPoints], ys[kMotionPoints];
    const int n = std::min ((int) pts.size(), kMotionPoints);
    for (int i = 0; i < n; ++i) { xs[i] = pts[(size_t) i].x; ys[i] = pts[(size_t) i].y; }
    if (n >= 2) synth.motionPath().setPoints (xs, ys, n);
}

std::vector<juce::Point<float>> NaturaProcessor::getMotionPoints() const
{
    auto& p = const_cast<NaturaProcessor*> (this)->synth.motionPath();
    std::vector<juce::Point<float>> out;
    for (int i = 0; i < p.size(); ++i) out.push_back ({ p.x (i), p.y (i) });
    return out;
}

//==============================================================================
static natura::SampleData* readAudioFile (juce::AudioFormatManager& fm, const juce::File& f, double maxSeconds)
{
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr || reader->lengthInSamples <= 0) return nullptr;
    const int len = (int) std::min<juce::int64> (reader->lengthInSamples, (juce::int64) (maxSeconds * reader->sampleRate));
    juce::AudioBuffer<float> buf ((int) std::max (1u, reader->numChannels), len);
    reader->read (&buf, 0, len, 0, true, true);
    auto* d = new natura::SampleData();
    d->sampleRate = reader->sampleRate;
    d->l.assign (buf.getReadPointer (0), buf.getReadPointer (0) + len);
    const float* rr = buf.getNumChannels() > 1 ? buf.getReadPointer (1) : buf.getReadPointer (0);
    d->r.assign (rr, rr + len);
    return d;
}

bool NaturaProcessor::loadSample (const juce::File& f)
{
    auto* d = readAudioFile (formats, f, 120.0);
    if (d == nullptr) return false;
    std::vector<float> mono ((size_t) d->length());
    for (int i = 0; i < d->length(); ++i) mono[(size_t) i] = 0.5f * (d->l[(size_t) i] + d->r[(size_t) i]);
    analysisResult = ReferenceAnalyzer::analyze (mono.data(), (int) mono.size(), d->sampleRate);
    synth.sampleSlot().publish (d);
    sampleFile = f;
    return true;
}

bool NaturaProcessor::loadImpulseResponse (const juce::File& f)
{
    std::unique_ptr<natura::SampleData> d (readAudioFile (formats, f, SpaceReverb::kMaxIrSeconds * 2.0));
    if (d == nullptr) return false;
    // resample (linear) to the current rate, trim to the convolver maximum
    const double ratio = d->sampleRate / currentRate;
    const int outLen = std::min ((int) (d->length() / ratio), (int) (SpaceReverb::kMaxIrSeconds * currentRate));
    std::vector<float> L ((size_t) outLen), R ((size_t) outLen);
    float peak = 1.0e-6f;
    for (int i = 0; i < outLen; ++i)
    {
        const double p = i * ratio; const int i0 = (int) p; const int i1 = std::min (i0 + 1, d->length() - 1); const float fr = (float) (p - i0);
        L[(size_t) i] = d->l[(size_t) i0] + fr * (d->l[(size_t) i1] - d->l[(size_t) i0]);
        R[(size_t) i] = d->r[(size_t) i0] + fr * (d->r[(size_t) i1] - d->r[(size_t) i0]);
        peak = std::max (peak, std::max (std::abs (L[(size_t) i]), std::abs (R[(size_t) i])));
    }
    for (auto* v : { &L, &R }) for (auto& x : *v) x *= 0.5f / peak;
    synth.fxRack().space().loadUserIR (L.data(), R.data(), outLen);
    irFile = f;
    return true;
}

void NaturaProcessor::clearImpulseResponse() { synth.fxRack().space().clearUserIR(); irFile = juce::File(); }

void NaturaProcessor::applyAnalysisToSource (int s, int what)
{
    const auto& a = analysisResult;
    if (! a.valid) return;
    auto set = [this] (int idx, float real) { if (auto* p = param (idx)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (real)); p->endChangeGesture(); } };
    if (what == 0)
    {   // envelope analysis → source ADSR
        set (pid::src (s, pid::SAttack), juce::jlimit (0.001f, 10.0f, a.attackSec));
        set (pid::src (s, pid::SDecay), juce::jlimit (0.01f, 10.0f, a.decaySec));
        set (pid::src (s, pid::SSustain), a.sustainLevel);
        set (pid::src (s, pid::SRelease), juce::jlimit (0.05f, 15.0f, a.decaySec * 1.5f));
    }
    else if (what == 1)
    {   // spectral analysis → FREQUENCY (octaves relative to a 1 kHz reference centroid), RESONANCE from tonality
        set (pid::src (s, pid::SFrequency), juce::jlimit (-3.0f, 3.0f, std::log2 (std::max (50.0f, a.spectralCentroidHz) / 1000.0f)));
        set (pid::src (s, pid::SResonance), juce::jlimit (0.0f, 1.0f, 1.0f - a.spectralFlatness * 1.5f));
    }
    else
    {   // temporal analysis → arpeggiator free rate / behaviour speed, texture → modulation amount
        if (a.onsetRate > 0.2f)
        {
            set (pid::src (s, pid::SArpRate), juce::jlimit (0.5f, 30.0f, a.onsetRate));
            set (pid::src (s, pid::SArpSync), a.rhythmRegularity > 0.7f ? 1.0f : 0.0f);
        }
        set (pid::src (s, pid::SModAmount), juce::jlimit (0.0f, 1.0f, a.roughness));
        if (a.loopConfidence > 0.5f && a.loopPeriodSec > 0.25f)
            set (pid::src (s, pid::SBehDuration), juce::jlimit (0.25f, 4.0f, a.loopPeriodSec / 4.0f));
    }
}

//==============================================================================
juce::ValueTree NaturaProcessor::makeExtraState() const
{
    juce::ValueTree x (kExtra);
    juce::StringArray ord; for (int v : getEffectOrder()) ord.add (juce::String (v));
    x.setProperty ("fxOrder", ord.joinIntoString (","), nullptr);
    juce::StringArray pts; for (auto& p : getMotionPoints()) pts.add (juce::String (p.x, 4) + ":" + juce::String (p.y, 4));
    x.setProperty ("motion", pts.joinIntoString (","), nullptr);
    juce::StringArray cc; for (int c = 0; c < 128; ++c) if (ccMap[(size_t) c].load() >= 0) cc.add (juce::String (c) + ":" + juce::String (ccMap[(size_t) c].load()));
    x.setProperty ("midiMap", cc.joinIntoString (","), nullptr);
    juce::StringArray lk; for (int i : locked) lk.add (juce::String (i));
    x.setProperty ("locks", lk.joinIntoString (","), nullptr);
    x.setProperty ("sample", sampleFile.getFullPathName(), nullptr);
    x.setProperty ("ir", irFile.getFullPathName(), nullptr);
    x.setProperty ("presetName", presets.currentPresetName(), nullptr);
    return x;
}

void NaturaProcessor::restoreExtraState (const juce::ValueTree& x)
{
    if (! x.isValid()) return;
    auto ord = juce::StringArray::fromTokens (x.getProperty ("fxOrder").toString(), ",", "");
    if (ord.size() == kNumEffects)
    {
        std::array<int, kNumEffects> o {}; std::array<bool, kNumEffects> seen {}; bool ok = true;
        for (int i = 0; i < kNumEffects; ++i) { o[(size_t) i] = juce::jlimit (0, kNumEffects - 1, ord[i].getIntValue()); ok &= ! seen[(size_t) o[(size_t) i]]; seen[(size_t) o[(size_t) i]] = true; }
        if (ok) setEffectOrder (o);
    }
    std::vector<juce::Point<float>> pts;
    for (auto& t : juce::StringArray::fromTokens (x.getProperty ("motion").toString(), ",", ""))
        pts.push_back ({ t.upToFirstOccurrenceOf (":", false, false).getFloatValue(), t.fromFirstOccurrenceOf (":", false, false).getFloatValue() });
    if (pts.size() >= 2) setMotionPoints (pts);
    if (x.hasProperty ("midiMap"))
    {
        for (auto& c : ccMap) c.store (-1);
        for (auto& t : juce::StringArray::fromTokens (x.getProperty ("midiMap").toString(), ",", ""))
        {
            const int cc = t.upToFirstOccurrenceOf (":", false, false).getIntValue(), p = t.fromFirstOccurrenceOf (":", false, false).getIntValue();
            if (juce::isPositiveAndBelow (cc, 128) && juce::isPositiveAndBelow (p, (int) params.size())) ccMap[(size_t) cc].store (p);
        }
    }
    if (x.hasProperty ("locks"))
    {
        locked.clear();
        for (auto& t : juce::StringArray::fromTokens (x.getProperty ("locks").toString(), ",", "")) locked.insert (t.getIntValue());
    }
    const juce::File smp (x.getProperty ("sample").toString());
    if (smp.existsAsFile() && smp != sampleFile) loadSample (smp);
    const juce::File ir (x.getProperty ("ir").toString());
    if (ir.existsAsFile() && ir != irFile) loadImpulseResponse (ir);
}

void NaturaProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    if (auto old = state.getChildWithName (kExtra); old.isValid()) state.removeChild (old, nullptr);
    state.appendChild (makeExtraState(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void NaturaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.hasType (apvts.state.getType())) return;
        const auto extra = tree.getChildWithName (kExtra);
        apvts.replaceState (tree);
        restoreExtraState (extra);   // hosts call this on the message thread; sample / IR loading happens here
    }
}

juce::AudioProcessorEditor* NaturaProcessor::createEditor() { return new NaturaEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NaturaProcessor(); }
