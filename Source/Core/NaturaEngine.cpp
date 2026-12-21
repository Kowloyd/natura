#include "NaturaEngine.h"

namespace natura
{
NaturaEngine::NaturaEngine()
{
    const auto& reg = ParamRegistry::get();
    float* b = ps.baseData();
    for (int i = 0; i < reg.size(); ++i) b[i] = reg.def (i).defV;
    ps.copyBaseToEffective();
}

void NaturaEngine::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    for (int s = 0; s < kNumSources; ++s) sources[(size_t) s].prepare (sampleRate, s, kControlBlock);
    sub.prepare (sampleRate);
    noiseGen.prepare (sampleRate);
    samplePlayer.prepare (sampleRate);
    seq.prepare (sampleRate);
    motion.prepare (sampleRate);
    rack.prepare (sampleRate, std::max (kControlBlock, maxBlockSize));
    glfo1.prepare (sampleRate, 0x61F01u); glfo2.prepare (sampleRate, 0x61F02u);
    randomGen.setSeed (0xD1CEu);
}

void NaturaEngine::allNotesOff() noexcept
{
    for (auto& s : sources) s.allNotesOff();
    sub.allNotesOff(); noiseGen.allNotesOff(); samplePlayer.allNotesOff();
    sustainDown = false; heldNotes = 0;
    seq.midiGate (false);
}

void NaturaEngine::reset()
{
    allNotesOff();
    rack.reset();
}

//==============================================================================
void NaturaEngine::handleMidi (const MidiEvent& e) noexcept
{
    using T = MidiEvent::Type;
    const int ch = clamp ((int) e.channel, 1, 16);
    switch (e.type)
    {
        case T::NoteOn:
        {
            if (e.value <= 0.0f) { MidiEvent off = e; off.type = T::NoteOff; handleMidi (off); return; }
            ++heldNotes; expr.lastVelocity = e.value;
            const bool pure = ps.getBool (pid::global (pid::PureSynthesis));
            if (pure)
            {
                for (int s = 0; s < kNumSources; ++s)
                    if (ps.getBool (pid::src (s, pid::SOn))) sources[(size_t) s].noteOn (e.number, e.value, ch, ps);
                if (ps.getBool (pid::sub (pid::SubOn))) sub.noteOn (e.number, e.value, ch);
                if (ps.getBool (pid::noise (pid::NzOn))) noiseGen.noteOn (e.number, e.value, ch);
            }
            if (ps.getBool (pid::sample (pid::SmpOn))) samplePlayer.noteOn (e.number, e.value, ch);
            seq.midiGate (heldNotes > 0);
            break;
        }
        case T::NoteOff:
            heldNotes = std::max (0, heldNotes - 1);
            for (auto& s : sources) s.noteOff (e.number, ch, sustainDown, ps);
            sub.noteOff (e.number, ch, sustainDown); noiseGen.noteOff (e.number, ch, sustainDown); samplePlayer.noteOff (e.number, ch, sustainDown);
            seq.midiGate (heldNotes > 0);
            break;
        case T::Controller:
            if (e.number == 1) expr.modWheel = e.value;
            else if (e.number == 64)
            {
                const bool down = e.value >= 0.5f;
                if (sustainDown && ! down) { for (auto& s : sources) s.sustainUp (ps); sub.sustainUp(); noiseGen.sustainUp(); samplePlayer.sustainUp(); }
                sustainDown = down;
            }
            else if (e.number == 74) expr.timbre = e.value;
            else if (e.number == 123) allNotesOff();
            else if (e.number == 120) reset();      // All Sound Off also clears effect tails
            break;
        case T::PitchBend:
            expr.bendSemis[(size_t) ch] = e.value * ps.get (pid::global (pid::PitchBendRange));
            if (ch == 1) expr.globalBend = e.value;
            break;
        case T::ChannelPressure: expr.pressure[(size_t) ch] = e.value; break;
        case T::PolyPressure:    expr.pressure[(size_t) ch] = std::max (expr.pressure[(size_t) ch] * 0.9f, e.value); break;
        case T::AllNotesOff:     allNotesOff(); break;
    }
}

void NaturaEngine::gatherModSources (int n) noexcept
{
    auto& m = modValues;
    for (int s = 0; s < kNumSources; ++s)
    {
        m[(size_t) (modsrc::SourceLfo0 + s)] = sources[(size_t) s].lfoValue;
        m[(size_t) (modsrc::SourceEnv0 + s)] = sources[(size_t) s].envValue;
        m[(size_t) (modsrc::Behaviour0 + s)] = sources[(size_t) s].behaviourValue;
    }
    m[modsrc::NoiseGen] = noiseGen.modValue;

    LFO::Settings a; a.shape = ps.getInt (pid::global (pid::GLfo1Shape)); a.rateHz = ps.getBase (pid::global (pid::GLfo1Rate));
    a.sync = ps.getBool (pid::global (pid::GLfo1Sync)); a.division = ps.getInt (pid::global (pid::GLfo1Division)); a.depth = ps.getBase (pid::global (pid::GLfo1Depth));
    LFO::Settings b; b.shape = ps.getInt (pid::global (pid::GLfo2Shape)); b.rateHz = ps.getBase (pid::global (pid::GLfo2Rate));
    b.sync = ps.getBool (pid::global (pid::GLfo2Sync)); b.division = ps.getInt (pid::global (pid::GLfo2Division)); b.depth = ps.getBase (pid::global (pid::GLfo2Depth));
    m[modsrc::GlobalLfo1] = glfo1.lastValue();
    m[modsrc::GlobalLfo2] = glfo2.lastValue();
    m[modsrc::Velocity] = expr.lastVelocity;
    m[modsrc::ModWheel] = expr.modWheel;
    m[modsrc::Aftertouch] = expr.pressure[1];
    float mpe = 0.0f; for (int c = 2; c <= 16; ++c) mpe = std::max (mpe, expr.pressure[(size_t) c]);
    m[modsrc::MpePressure] = mpe;
    m[modsrc::MpeTimbre] = expr.timbre;
    m[modsrc::PitchBend] = expr.globalBend;

    // random generator: sample & hold at Random Rate, smoothed by Random Smooth
    const float rate = ps.getBase (pid::global (pid::RandomRate)), smooth = ps.getBase (pid::global (pid::RandomSmooth));
    randomPhase += rate * (float) n / (float) sr;
    if (randomPhase >= 1.0f) { randomPhase -= std::floor (randomPhase); randomTarget = randomGen.bipolar(); }
    const float k = smooth < 0.01f ? 1.0f : 1.0f - std::exp (-(float) n / (smooth * 0.5f * (float) sr / std::max (0.05f, rate)));
    randomValue += (randomTarget - randomValue) * k;
    m[modsrc::RandomGen] = randomValue;

    m[modsrc::SeqValue] = seq.valueOut();
    m[modsrc::SeqGate] = seq.gateOut();
    const auto& ms = motion.current();
    m[modsrc::MotionX] = ms.x; m[modsrc::MotionY] = ms.y; m[modsrc::MotionSpeed] = ms.speed;
    m[modsrc::None] = 0.0f;
    glfoSettings1 = a; glfoSettings2 = b;
}

void NaturaEngine::routeModule (const float* l, const float* r, int n, int output, float fxSend, float spaceSend, float gain) noexcept
{
    for (int i = 0; i < n; ++i)
    {
        const float a = l[i] * gain, b = r[i] * gain;
        if (output != 2) { dryL[(size_t) i] += a; dryR[(size_t) i] += b; }                 // Main + FX / Dry Only
        if (output == 0) { fxL[(size_t) i] += a * fxSend; fxR[(size_t) i] += b * fxSend; }
        if (output == 2) { fxL[(size_t) i] += a; fxR[(size_t) i] += b; }                   // FX Only
        if (output != 1) { spL[(size_t) i] += a * spaceSend; spR[(size_t) i] += b * spaceSend; }
    }
}

//==============================================================================
void NaturaEngine::process (float* outL, float* outR, int numSamples, const MidiEvent* events, int numEvents, const TransportInfo& transport) noexcept
{
    const SampleData* sampleData = samples.acquire();
    int ev = 0;
    float pkL = 0.0f, pkR = 0.0f;
    const double ppqPerSample = transport.bpm / 60.0 / sr;

    for (int pos = 0; pos < numSamples; pos += kControlBlock)
    {
        const int n = std::min (kControlBlock, numSamples - pos);
        // fresh host values first, so MIDI handling sees the current On/Off states of this block
        ps.copyBaseToEffective();
        while (ev < numEvents && events[ev].sampleOffset < pos + n) handleMidi (events[ev++]);

        TransportInfo t = transport;
        t.ppqAtBlockStart = transport.ppqAtBlockStart + pos * ppqPerSample;

        // --- modulation ---
        gatherModSources (n);
        glfo1.advance (n, glfoSettings1, t); glfo2.advance (n, glfoSettings2, t);
        mm.apply (ps, modValues.data());

        // --- event sequencer ---
        SeqEvent sev[EventSequencer::kMaxEvents];
        const int ns = seq.process (n, ps, t, sev);
        for (int k = 0; k < ns; ++k)
        {
            const auto& e = sev[k];
            for (int s = 0; s < kNumSources; ++s)
            {
                if (! (e.targets & (1u << s)) || ! ps.getBool (pid::src (s, pid::SOn))) continue;
                auto& src = sources[(size_t) s];
                if (e.kind == SeqEvent::Kind::Note) src.sequencerNote (e.note, e.velocity, e.gateSamples);
                else if (e.kind == SeqEvent::Kind::Procedural) src.sequencerEvent (e.velocity, e.note, e.gateSamples, ps);
                else src.sequencerStage (ps);
            }
        }
        motion.process (n, ps, t, path);

        // --- generators ---
        std::fill (dryL.begin(), dryL.end(), 0.0f); std::fill (dryR.begin(), dryR.end(), 0.0f);
        std::fill (fxL.begin(), fxL.end(), 0.0f);   std::fill (fxR.begin(), fxR.end(), 0.0f);
        std::fill (spL.begin(), spL.end(), 0.0f);   std::fill (spR.begin(), spR.end(), 0.0f);

        const bool pure = ps.getBool (pid::global (pid::PureSynthesis));
        const bool smpOn = ps.getBool (pid::sample (pid::SmpOn)) && sampleData != nullptr;
        const float blend = ps.get (pid::global (pid::HybridBlend));
        const float procGain = (pure && smpOn) ? std::cos (blend * kHalfPi) : 1.0f;
        const float smpGain  = (pure && smpOn) ? std::sin (blend * kHalfPi) : 1.0f;

        if (pure)
        {
            for (int s = 0; s < kNumSources; ++s)
            {
                std::fill (tmpL.begin(), tmpL.end(), 0.0f); std::fill (tmpR.begin(), tmpR.end(), 0.0f);
                sources[(size_t) s].render (tmpL.data(), tmpR.data(), n, ps, t, expr);
                routeModule (tmpL.data(), tmpR.data(), n, ps.getInt (pid::src (s, pid::SOutput)),
                             ps.get (pid::src (s, pid::SFxSend)), ps.get (pid::src (s, pid::SSpaceSend)), procGain);
            }
            std::fill (tmpL.begin(), tmpL.end(), 0.0f); std::fill (tmpR.begin(), tmpR.end(), 0.0f);
            sub.render (tmpL.data(), tmpR.data(), n, ps, t, expr);
            routeModule (tmpL.data(), tmpR.data(), n, ps.getInt (pid::sub (pid::SubOutput)), ps.get (pid::sub (pid::SubFxSend)), 0.0f, procGain);
            std::fill (tmpL.begin(), tmpL.end(), 0.0f); std::fill (tmpR.begin(), tmpR.end(), 0.0f);
            noiseGen.render (tmpL.data(), tmpR.data(), n, ps, t);
            routeModule (tmpL.data(), tmpR.data(), n, ps.getInt (pid::noise (pid::NzOutput)), ps.get (pid::noise (pid::NzFxSend)), 0.0f, procGain);
        }
        if (smpOn)
        {
            std::fill (tmpL.begin(), tmpL.end(), 0.0f); std::fill (tmpR.begin(), tmpR.end(), 0.0f);
            samplePlayer.render (tmpL.data(), tmpR.data(), n, ps, expr, sampleData);
            routeModule (tmpL.data(), tmpR.data(), n, ps.getInt (pid::sample (pid::SmpOutput)), ps.get (pid::sample (pid::SmpFxSend)), 0.0f, smpGain);
        }

        // --- cinematic rack ---
        FxContext fc; fc.transport = t; fc.motion = &motion.current(); fc.auxL = spL.data(); fc.auxR = spR.data();
        rack.process (fxL.data(), fxR.data(), n, ps, fc);

        // --- master ---
        const float natural = ps.get (pid::global (pid::NaturalLevel)), cinematic = ps.get (pid::global (pid::CinematicLevel));
        const float master = dbToGain (ps.get (pid::global (pid::MasterVolume)));
        for (int i = 0; i < n; ++i)
        {
            float a = (dryL[(size_t) i] * natural + fxL[(size_t) i] * cinematic) * master;
            float b = (dryR[(size_t) i] * natural + fxR[(size_t) i] * cinematic) * master;
            // soft-knee safety limiter above -0.5 dBFS (transparent below)
            auto clipper = [] (float x) { const float ax = std::abs (x); return ax < 0.94f ? x : std::copysign (0.94f + 0.06f * fastTanh ((ax - 0.94f) / 0.06f), x); };
            a = clipper (std::isfinite (a) ? a : 0.0f); b = clipper (std::isfinite (b) ? b : 0.0f);
            outL[pos + i] = a; outR[pos + i] = b;
            pkL = std::max (pkL, std::abs (a)); pkR = std::max (pkR, std::abs (b));
        }
    }
    while (ev < numEvents) handleMidi (events[ev++]);
    peakL.store (std::max (pkL, peakL.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
    peakR.store (std::max (pkR, peakR.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
}
} // namespace natura
