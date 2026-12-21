// NATURA — procedural Event Sequencer: 16 steps with probability, value and random variation.
// Triggers notes, procedural events or behaviour-stage advances on any selection of sources.
#pragma once
#include "../Core/Parameters.h"

namespace natura
{
struct SeqEvent
{
    enum class Kind : uint8_t { Note, Procedural, Stage };
    Kind kind = Kind::Procedural;
    uint8_t targets = 0;  // bit mask of sources
    int note = 60;
    float velocity = 1.0f;
    int gateSamples = 0;
};

class EventSequencer
{
public:
    static constexpr int kMaxEvents = 8;
    void prepare (double sampleRate) noexcept { sr = sampleRate; rng.setSeed (0x5E9u); phase = 0; nextStep = 0; restart = true; }
    void midiGate (bool anyNoteHeld) noexcept { if (anyNoteHeld && ! gateHeld) restart = true; gateHeld = anyNoteHeld; }

    int process (int n, const ParamSnapshot& ps, const TransportInfo& t, SeqEvent* out) noexcept
    {
        using namespace pid;
        int count = 0;
        const bool on = ps.getBool (seq (SeqOn));
        const int trig = ps.getInt (seq (SeqTrigger));
        bool running = on && (trig == 0 || (trig == 1 && t.isPlaying) || (trig == 2 && gateHeld));
        if (! running) { restart = true; gateValue = std::max (0.0f, gateValue - (float) n / (0.02f * (float) sr)); currentStep.store (-1); return 0; }

        const bool sync = ps.getBool (seq (SeqSync));
        const int length = clamp (ps.getInt (seq (SeqLength)), 1, kSeqSteps);
        const double stepsPerSample = sync ? divisionToHz (ps.getInt (seq (SeqDivision)), t.bpm) / sr : (double) ps.get (seq (SeqRate)) / sr;
        const float swing = ps.get (seq (SeqSwing)), gate = ps.get (seq (SeqGate)), variation = ps.get (seq (SeqVariation));
        if (sync && t.isPlaying && t.hasPpq && trig != 2)
        {
            const double beats = kSyncDivisionBeats[(size_t) clamp (ps.getInt (seq (SeqDivision)), 0, 15)];
            const double hp = t.ppqAtBlockStart / beats;
            if (restart || std::abs (hp - phase) > 0.01) { phase = hp; nextStep = (long long) std::ceil (hp - 1.0e-9); if (restart && hp - std::floor (hp) < 0.02) nextStep = (long long) std::floor (hp); restart = false; }
        }
        else if (restart) { phase = 0.0; nextStep = 0; restart = false; }

        for (int i = 0; i < n; ++i)
        {
            const double trigAt = (double) nextStep + ((nextStep & 1) ? swing * 0.5 : 0.0) + jitter;
            if (phase >= trigAt)
            {
                const int step = (int) (nextStep % length);
                currentStep.store (step, std::memory_order_relaxed);
                const bool active = ps.getBool (seqStep (step, 0));
                const float prob = ps.get (seqStep (step, 1));
                const float value = ps.get (seqStep (step, 2));
                if (active && rng.uniform() < prob && count < kMaxEvents)
                {
                    SeqEvent e;
                    const int mode = ps.getInt (seq (SeqMode));
                    e.kind = mode == 0 ? SeqEvent::Kind::Note : mode == 1 ? SeqEvent::Kind::Procedural : SeqEvent::Kind::Stage;
                    for (int s = 0; s < kNumSources; ++s) if (ps.getBool (seq (SeqTarget0 + s))) e.targets |= (uint8_t) (1u << s);
                    e.velocity = clamp (value * (1.0f + variation * 0.4f * rng.bipolar()), 0.02f, 1.0f);
                    e.note = ps.getInt (seq (SeqRoot)) + (int) std::lround ((value - 0.5f) * 24.0f * variation);
                    e.gateSamples = std::max (32, (int) (gate / std::max (1.0e-6, stepsPerSample)));
                    out[count++] = e;
                    lastValue = value; gateValue = 1.0f; gateRemaining = e.gateSamples;
                }
                ++nextStep;
                jitter = variation * 0.15 * rng.uniform();
            }
            phase += stepsPerSample;
            if (gateRemaining > 0 && --gateRemaining == 0) gateValue = 0.0f;
        }
        return count;
    }

    float valueOut() const noexcept { return lastValue; }
    float gateOut() const noexcept { return gateValue; }
    std::atomic<int> currentStep { -1 };

private:
    double sr = 48000.0, phase = 0.0, jitter = 0.0;
    long long nextStep = 0;
    bool restart = true, gateHeld = false;
    float lastValue = 0.0f, gateValue = 0.0f;
    int gateRemaining = 0;
    Rng rng;
};
} // namespace natura
