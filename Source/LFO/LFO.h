// NATURA — LFO with 7 shapes, phase offset, fade-in, free rate or tempo sync locked to host PPQ.
#pragma once
#include "../Core/Common.h"

namespace natura
{
class LFO
{
public:
    enum Shape { Sine = 0, Triangle, Square, SawUp, SawDown, Random, SampleHold, NumShapes };

    void prepare (double sampleRate, uint32_t seed) noexcept { sr = (float) sampleRate; rng.setSeed (seed); prevRand = rng.bipolar(); nextRand = rng.bipolar(); }
    void retrigger() noexcept { phase = 0.0; fadeLevel = 0.0f; }

    struct Settings
    {
        int shape = Sine; float rateHz = 1.0f; bool sync = false; int division = 3;
        float depth = 1.0f; float phaseDeg = 0.0f; float fadeSeconds = 0.0f;
    };

    /** Advances numSamples and returns the bipolar value (-1..1) * depth * fade at the start of the block. */
    float advance (int numSamples, const Settings& s, const TransportInfo& t) noexcept
    {
        const double offset = s.phaseDeg / 360.0;
        double p;
        if (s.sync && t.isPlaying && t.hasPpq)
        {
            const double beats = kSyncDivisionBeats[(size_t) clamp (s.division, 0, 15)];
            const double cycles = t.ppqAtBlockStart / beats;
            const double newPhase = cycles - std::floor (cycles);
            if (newPhase < phase - 0.5) cycleWrapped();      // keep random shapes stepping
            phase = newPhase;
        }
        p = phase + offset; p -= std::floor (p);
        const float v = shapeValue (s.shape, (float) p);

        const double hz = s.sync ? divisionToHz (s.division, t.bpm) : (double) s.rateHz;
        if (! (s.sync && t.isPlaying && t.hasPpq))
        {
            phase += hz * numSamples / sr;
            if (phase >= 1.0) { phase -= std::floor (phase); cycleWrapped(); }
        }
        if (s.fadeSeconds > 0.001f) fadeLevel = std::min (1.0f, fadeLevel + (float) numSamples / (s.fadeSeconds * sr));
        else fadeLevel = 1.0f;
        last = v * s.depth * fadeLevel;
        return last;
    }
    float lastValue() const noexcept { return last; }

private:
    void cycleWrapped() noexcept { prevRand = nextRand; nextRand = rng.bipolar(); held = nextRand; }
    float shapeValue (int shape, float p) const noexcept
    {
        switch (shape)
        {
            case Sine:      return std::sin (kTwoPi * p);
            case Triangle:  return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
            case Square:    return p < 0.5f ? 1.0f : -1.0f;
            case SawUp:     return 2.0f * p - 1.0f;
            case SawDown:   return 1.0f - 2.0f * p;
            case Random:    { const float t = 0.5f - 0.5f * std::cos (kPi * p); return prevRand + (nextRand - prevRand) * t; }
            case SampleHold:return held;
            default:        return 0.0f;
        }
    }
    Rng rng;
    float sr = 48000.0f, fadeLevel = 1.0f, prevRand = 0, nextRand = 0, held = 0, last = 0;
    double phase = 0.0;
};
} // namespace natura
