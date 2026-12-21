// NATURA — an independent source synthesizer module: 32-voice pool of one procedural generator, with its own
// ADSR, LFO, high-pass filter, organic modulation, arpeggiator, behaviour engine, routing and sends.
#pragma once
#include "SourceGenerator.h"
#include "../Core/Parameters.h"
#include "../Envelopes/ADSR.h"
#include "../LFO/LFO.h"
#include "../Arpeggiator/Arpeggiator.h"
#include "../DSP/Filters.h"
#include <memory>

namespace natura
{
/** Expression state shared by all modules (per MIDI channel for MPE). */
struct ExpressionState
{
    std::array<float, 17> bendSemis {};   // index = MIDI channel (1..16)
    std::array<float, 17> pressure {};
    float timbre = 0.0f, modWheel = 0.0f, lastVelocity = 0.0f, globalBend = 0.0f;
    float bendFor (int channel) const noexcept { return bendSemis[(size_t) clamp (channel, 1, 16)] + (channel != 1 ? bendSemis[1] : 0.0f); }
};

std::unique_ptr<SourceGenerator> createSourceGenerator (int sourceIndex);

class SourceModule
{
public:
    void prepare (double sampleRate, int sourceIndex, int maxBlockSize)
    {
        sr = sampleRate; index = sourceIndex;
        for (int v = 0; v < kVoicesPerModule; ++v)
        {
            auto& vc = voices[(size_t) v];
            if (vc.gen == nullptr) vc.gen = createSourceGenerator (sourceIndex);
            const uint32_t seed = 0x1000193u * (uint32_t) (sourceIndex * 64 + v + 1);
            vc.gen->prepare (sampleRate, seed);
            vc.env.prepare (sampleRate);
            vc.hpfL.prepare (sampleRate); vc.hpfR.prepare (sampleRate);
            vc.hpfL.setMode (dsp::SVF::Mode::HighPass); vc.hpfR.setMode (dsp::SVF::Mode::HighPass);
            vc.beh.prepare (sampleRate, sourceIndex);
            vc.micro.prepare (sampleRate); vc.micro.seed (seed ^ 0xFACEu);
            vc.seed = seed;
            vc.reset();
        }
        moduleBeh.prepare (sampleRate, sourceIndex);
        lfo.prepare (sampleRate, 0xBEEF00u + (uint32_t) sourceIndex);
        arp.prepare (sampleRate, 0xA59u + (uint32_t) sourceIndex);
        tmpL.assign ((size_t) std::max (kControlBlock, maxBlockSize), 0.0f);
        tmpR.assign ((size_t) std::max (kControlBlock, maxBlockSize), 0.0f);
        continuousStarted = false;
    }

    // ---- MIDI from the engine --------------------------------------------------------------------------
    void noteOn (int note, float velocity, int channel, const ParamSnapshot& ps) noexcept
    {
        const bool arpOn = ps.getBool (P (pid::SArpOn));
        const bool arpProcedural = ps.getInt (P (pid::SArpTarget)) == 1;
        if (arpOn) arp.noteOn (note, velocity, ps.getBool (P (pid::SArpHold)));
        if (! arpOn || arpProcedural) startVoice (note, velocity, channel, -1);
    }
    void noteOff (int note, int channel, bool sustainDown, const ParamSnapshot& ps) noexcept
    {
        const bool arpOn = ps.getBool (P (pid::SArpOn));
        if (arpOn) arp.noteOff (note, ps.getBool (P (pid::SArpHold)));
        if (arpOn && ps.getInt (P (pid::SArpTarget)) == 0) return;
        for (auto& v : voices)
            if (v.isActive() && v.note == note && v.channel == channel && ! v.fromArp && v.held)
            {
                if (sustainDown) v.sustained = true; else releaseVoice (v, ps);
            }
    }
    void sustainUp (const ParamSnapshot& ps) noexcept
    {
        for (auto& v : voices) if (v.isActive() && v.sustained) { v.sustained = false; releaseVoice (v, ps); }
    }
    void allNotesOff() noexcept { for (auto& v : voices) if (v.isActive()) { v.held = false; v.env.noteOff(); } arp.reset(); }

    /** Event Sequencer: procedural event (spawns a short one-shot voice if nothing is sounding). */
    void sequencerEvent (float strength, int rootNote, int gateSamples, const ParamSnapshot& ps) noexcept
    {
        bool any = false;
        for (auto& v : voices)
            if (v.isActive() && ! v.env.isReleasing())
            {
                v.pendingEvent = std::max (v.pendingEvent, strength); any = true;
                if (ps.getInt (P (pid::SBehTrigger)) == 2) v.restartBehaviour = true;
            }
        if (! any) { if (auto* v = startVoice (rootNote, strength, 1, gateSamples)) v->pendingEvent = 0.0f; }
    }
    void sequencerNote (int note, float vel, int gateSamples) noexcept { startVoice (note, vel, 1, gateSamples); }
    void sequencerStage (const ParamSnapshot& ps) noexcept
    {
        const auto s = behaviourSettings (ps);
        for (auto& v : voices) if (v.isActive()) v.beh.forceAdvance (s);
        moduleBeh.forceAdvance (s);
    }

    // ---- audio -------------------------------------------------------------------------------------------
    /** Renders n (<= kControlBlock) samples, adding into outL/outR (pre-routing bus). */
    void render (float* outL, float* outR, int n, const ParamSnapshot& ps, const TransportInfo& t, const ExpressionState& ex) noexcept
    {
        // Arpeggiator (runs even when the source is muted so timing stays coherent)
        ArpEvent evs[Arpeggiator::kMaxEvents];
        Arpeggiator::Settings as;
        as.enabled = ps.getBool (P (pid::SArpOn)); as.mode = ps.getInt (P (pid::SArpMode)); as.rateHz = ps.get (P (pid::SArpRate));
        as.sync = ps.getBool (P (pid::SArpSync)); as.division = ps.getInt (P (pid::SArpDivision)); as.gate = ps.get (P (pid::SArpGate));
        as.swing = ps.get (P (pid::SArpSwing)); as.octaves = ps.getInt (P (pid::SArpOctaves)); as.steps = ps.getInt (P (pid::SArpSteps));
        as.hold = ps.getBool (P (pid::SArpHold)); as.proceduralTarget = ps.getInt (P (pid::SArpTarget)) == 1;
        if (as.enabled != arpWasOn) { if (! as.enabled) { arp.reset(); for (auto& v : voices) if (v.fromArp) releaseVoice (v, ps); } arpWasOn = as.enabled; }
        if (as.enabled)
        {
            const int count = arp.process (n, as, t, evs);
            for (int e = 0; e < count; ++e)
            {
                const auto& ev = evs[e];
                if (ev.kind == ArpEvent::Kind::NoteOn) { if (auto* v = startVoice (ev.note, ev.velocity, 1, -1)) v->fromArp = true; }
                else if (ev.kind == ArpEvent::Kind::NoteOff) { for (auto& v : voices) if (v.isActive() && v.fromArp && v.note == ev.note && v.held) releaseVoice (v, ps); }
                else
                    for (auto& v : voices)
                        if (v.isActive() && ! v.env.isReleasing())
                        {
                            v.pendingEvent = std::max (v.pendingEvent, ev.velocity);
                            if (ps.getInt (P (pid::SBehTrigger)) == 1) v.restartBehaviour = true;
                        }
            }
        }

        // LFO
        LFO::Settings ls;
        ls.shape = ps.getInt (P (pid::SLfoShape)); ls.rateHz = ps.get (P (pid::SLfoRate)); ls.sync = ps.getBool (P (pid::SLfoSync));
        ls.division = ps.getInt (P (pid::SLfoDivision)); ls.depth = ps.get (P (pid::SLfoDepth)); ls.phaseDeg = ps.get (P (pid::SLfoPhase));
        ls.fadeSeconds = ps.get (P (pid::SLfoFade));
        lfoValue = lfo.advance (n, ls, t);
        const int lfoDest = ps.getInt (P (pid::SLfoDest));

        const bool on = ps.getBool (P (pid::SOn));
        const auto bs = behaviourSettings (ps);
        const bool continuous = ps.getInt (P (pid::SBehTrigger)) == 3;
        if (continuous)
        {
            if (! continuousStarted) { auto cs = bs; moduleBeh.start (0xC0FFEEu + (uint32_t) index, cs); continuousStarted = true; }
            auto cs = bs; if (cs.mode == BehaviourEngine::HoldRelease || cs.mode == BehaviourEngine::OneShot) cs.mode = BehaviourEngine::Loop;
            moduleBeh.process (n, cs);
        }
        else continuousStarted = false;

        // Module-level (modulated) values
        const float level = ps.get (P (pid::SLevel)) * (lfoDest == 2 ? 1.0f + 0.5f * (lfoValue - std::abs (ls.depth)) : 1.0f);
        const float pan = ps.get (P (pid::SPan)) + (lfoDest == 3 ? lfoValue : 0.0f);
        const float freqOct = ps.get (P (pid::SFrequency)) + (lfoDest == 0 ? lfoValue * 2.0f : 0.0f);
        const float reso = clamp (ps.get (P (pid::SResonance)) + (lfoDest == 1 ? lfoValue * 0.5f : 0.0f), 0.0f, 1.0f);
        const float hpfHz = clamp (ps.get (P (pid::SHpfCutoff)) * (lfoDest == 4 ? std::exp2 (lfoValue * 3.0f) : 1.0f), 20.0f, 16000.0f);
        const float hpfRes = ps.get (P (pid::SHpfRes));
        const float modAmount = clamp (ps.get (P (pid::SModAmount)) + (lfoDest == 7 ? lfoValue : 0.0f), 0.0f, 1.0f);
        const float modRate = ps.get (P (pid::SModRate));
        const auto& reg = ParamRegistry::get();
        float physBase[kNumPhys];
        for (int k = 0; k < kNumPhys; ++k) physBase[k] = ps.get (pid::phys (index, k));
        for (int k = 0; k < 2; ++k)
            if ((lfoDest == 5 && k == 0) || (lfoDest == 6 && k == 1))
            {
                const auto& d = reg.def (pid::phys (index, k));
                if (d.kind == ParamKind::Float) physBase[k] = clamp (physBase[k] + lfoValue * 0.5f * (d.maxV - d.minV), d.minV, d.maxV);
            }

        float envMax = 0.0f, behMax = 0.0f; int activeCount = 0; int newestStage = -1; float newestProgress = 0; uint64_t newestAge = 0;
        ADSRParams adsr { ps.get (P (pid::SAttack)), ps.get (P (pid::SDecay)), ps.get (P (pid::SSustain)), ps.get (P (pid::SRelease)) };

        for (auto& v : voices)
        {
            if (! v.isActive()) continue;
            // A stolen voice keeps rendering its old sound through the 1.5 ms steal fade, then restarts.
            if (v.pendingStart && ! (v.wasStolen && v.env.isActive())) beginVoice (v, bs);

            v.env.set (adsr.a, adsr.d, adsr.s, adsr.r);
            v.micro.setRate (modRate);
            const float micro = v.micro.advance (n) * modAmount;

            const BehaviourState* bst;
            if (continuous) bst = &moduleBeh.current();
            else
            {
                if (v.restartBehaviour) { v.beh.start (v.seed ^ (uint32_t) (++v.eventCount * 7919u), bs); v.restartBehaviour = false; }
                bst = &v.beh.process (n, bs);
            }

            // physical params with per-voice organic micro variation (±8 % of range × mod amount)
            for (int k = 0; k < kNumPhys; ++k)
            {
                const auto& d = reg.def (pid::phys (index, k));
                v.phys[k] = d.kind == ParamKind::Float ? clamp (physBase[k] + micro * 0.08f * (d.maxV - d.minV) * microSign (k), d.minV, d.maxV) : physBase[k];
            }

            GenContext ctx;
            ctx.noteHz = midiToHz ((float) v.note + ex.bendFor (v.channel));
            ctx.noteRatio = ctx.noteHz / 261.6256f;
            ctx.freqOct = freqOct; ctx.resonance = reso; ctx.micro = micro; ctx.modAmount = modAmount;
            ctx.velocity = 0.25f + 0.75f * v.velocity;
            ctx.phys = v.phys; ctx.beh = bst; ctx.sampleRate = (float) sr;

            if (v.needsGenStart) { v.gen->start (ctx); v.needsGenStart = false; }
            if (v.pendingEvent > 0.0f) { v.gen->triggerEvent (v.pendingEvent, ctx); v.pendingEvent = 0.0f; }

            v.gen->render (tmpL.data(), tmpR.data(), n, ctx);

            // behaviour-driven release: One-Shot ends by itself; Hold&Release / Loop play their tail after note-off
            if (! continuous && bs.mode != BehaviourEngine::Off)
            {
                if (bst->finished && ! v.env.isReleasing()) v.env.noteOff();
            }
            if (v.autoRelease > 0 && (v.autoRelease -= n) <= 0) releaseVoice (v, ps);

            v.hpfL.set (hpfHz, hpfRes * 0.9f); v.hpfR.set (hpfHz, hpfRes * 0.9f);
            float gl, gr; panGains (pan + bst->motion * 0.6f, gl, gr);
            // output calibration per engine (measured at default settings, behaviour off) so all sources sit at
            // comparable loudness: impulsive engines matched by peak, continuous engines by RMS
            static constexpr float kTrimDb[kNumSources] { -3.0f, -9.0f, -6.0f, 3.0f, 6.0f, 5.0f, 7.0f, 6.0f };
            const float g = level * 1.41f * std::pow (10.0f, kTrimDb[index] / 20.0f);
            for (int i = 0; i < n; ++i)
            {
                const float e = v.env.process() * g;
                float a = tmpL[(size_t) i], b = tmpR[(size_t) i];
                a = v.dcL.process (a); b = v.dcR.process (b);
                if (hpfHz > 21.0f) { a = v.hpfL.process (a); b = v.hpfR.process (b); }
                if (! std::isfinite (a) || ! std::isfinite (b)) { a = b = 0.0f; v.hpfL.reset(); v.hpfR.reset(); }   // safety net
                outL[i] += on ? a * e * gl : 0.0f;
                outR[i] += on ? b * e * gr : 0.0f;
            }
            envMax = std::max (envMax, v.env.value());
            behMax = std::max (behMax, bst->intensity);
            ++activeCount;
            if (v.age >= newestAge) { newestAge = v.age; newestStage = bst->stage; newestProgress = bst->progress; }
        }
        if (continuous) { newestStage = moduleBeh.current().stage; newestProgress = moduleBeh.current().progress; behMax = moduleBeh.current().intensity; }
        envValue = envMax; behaviourValue = behMax;
        guiStage.store (newestStage, std::memory_order_relaxed);
        guiProgress.store (newestProgress, std::memory_order_relaxed);
        guiVoices.store (activeCount, std::memory_order_relaxed);
    }

    // modulation-source outputs
    float lfoValue = 0.0f, envValue = 0.0f, behaviourValue = 0.0f;
    // GUI feedback (read on the message thread)
    std::atomic<int> guiStage { -1 }, guiVoices { 0 };
    std::atomic<float> guiProgress { 0.0f };

private:
    struct ADSRParams { float a, d, s, r; };

    struct Voice
    {
        std::unique_ptr<SourceGenerator> gen;
        ADSR env;
        dsp::SVF hpfL, hpfR;
        dsp::DCBlocker dcL, dcR;
        BehaviourEngine beh;
        RandomWalk micro;
        float phys[kNumPhys] {};
        int note = -1, channel = 1, autoRelease = 0;
        float velocity = 1.0f, pendingEvent = 0.0f;
        bool held = false, sustained = false, fromArp = false, pendingStart = false, needsGenStart = false;
        bool restartBehaviour = false, wasStolen = false, allocated = false;
        uint64_t age = 0; uint32_t seed = 1, eventCount = 0;
        void reset() noexcept { env.reset(); note = -1; held = sustained = fromArp = pendingStart = needsGenStart = restartBehaviour = wasStolen = allocated = false; pendingEvent = 0; autoRelease = 0; }
        bool isActive() const noexcept { return allocated && (pendingStart || env.isActive()); }
    };

    static float microSign (int k) noexcept { return (k * 0x9E37 & 2) ? 1.0f : -0.7f; }
    int P (int p) const noexcept { return pid::src (index, p); }

    BehaviourEngine::Settings behaviourSettings (const ParamSnapshot& ps) const noexcept
    {
        BehaviourEngine::Settings s;
        s.mode = ps.getInt (P (pid::SBehMode)); s.speed = ps.get (P (pid::SBehSpeed)); s.intensity = ps.get (P (pid::SBehIntensity));
        s.duration = ps.get (P (pid::SBehDuration)); s.randomness = ps.get (P (pid::SBehRandom)); s.variation = ps.get (P (pid::SBehVariation));
        s.transition = ps.get (P (pid::SBehTransition)); s.sequence = ps.getInt (P (pid::SBehSequence));
        return s;
    }

    Voice* startVoice (int note, float vel, int channel, int autoReleaseSamples) noexcept
    {
        Voice* target = nullptr;
        for (auto& v : voices) if (! v.isActive()) { target = &v; break; }
        bool stolen = false;
        if (target == nullptr)
        {   // steal: quietest releasing voice, otherwise the oldest
            float best = 1.0e9f;
            for (auto& v : voices) if (v.env.isReleasing() && v.env.value() < best) { best = v.env.value(); target = &v; }
            if (target == nullptr) { uint64_t oldest = UINT64_MAX; for (auto& v : voices) if (v.age < oldest) { oldest = v.age; target = &v; } }
            stolen = true;
        }
        if (target == nullptr) return nullptr;
        auto& v = *target;
        if (stolen) v.env.steal(); else v.env.reset();
        v.allocated = true; v.wasStolen = stolen;
        v.note = note; v.channel = channel; v.velocity = clamp (vel, 0.0f, 1.0f);
        v.held = true; v.sustained = false; v.fromArp = false; v.pendingStart = true; v.pendingEvent = 0.0f;
        v.autoRelease = autoReleaseSamples > 0 ? autoReleaseSamples : 0;
        v.age = ++ageCounter;
        return &v;
    }

    void beginVoice (Voice& v, const BehaviourEngine::Settings& bs) noexcept
    {
        v.pendingStart = false; v.wasStolen = false;
        v.hpfL.reset(); v.hpfR.reset(); v.dcL.reset(); v.dcR.reset();
        v.beh.start (v.seed ^ (uint32_t) (v.age * 2654435761u), bs);
        v.needsGenStart = true;
        v.env.noteOn();
    }

    void releaseVoice (Voice& v, const ParamSnapshot& ps) noexcept
    {
        if (! v.held && ! v.pendingStart) return;
        v.held = false; v.sustained = false;
        if (v.pendingStart) { v.reset(); return; }
        const int mode = ps.getInt (P (pid::SBehMode));
        const bool continuous = ps.getInt (P (pid::SBehTrigger)) == 3;
        if (mode == BehaviourEngine::Off || continuous) v.env.noteOff();
        else if (mode == BehaviourEngine::OneShot) { /* ignores note-off: finishes the event, then releases */ }
        else v.beh.release();
    }

    double sr = 48000.0;
    int index = 0;
    std::array<Voice, kVoicesPerModule> voices;
    BehaviourEngine moduleBeh;
    LFO lfo;
    Arpeggiator arp;
    bool arpWasOn = false, continuousStarted = false;
    uint64_t ageCounter = 0;
    std::vector<float> tmpL, tmpR;
};
} // namespace natura
