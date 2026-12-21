// NATURA — analogue-style exponential ADSR (click-free retrigger, steal fade).
#pragma once
#include "../Core/Common.h"

namespace natura
{
class ADSR
{
public:
    enum class Stage : uint8_t { Idle, Attack, Decay, Sustain, Release, Steal };

    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; stealCoef = std::exp (-1.0f / (0.0015f * sr)); }
    void set (float attackS, float decayS, float sustainLevel, float releaseS) noexcept
    {
        // Attack overshoots to 1.3 so the curve is convex-concave like an RC charge and reaches 1 in ~attack time.
        attackCoef  = coefFor (attackS, 1.3f, 0.3f);
        decayCoef   = std::exp (-4.6f / (std::max (0.001f, decayS) * sr));
        releaseCoef = std::exp (-4.6f / (std::max (0.001f, releaseS) * sr));
        sustain = clamp (sustainLevel, 0.0f, 1.0f);
    }
    void noteOn() noexcept { stage = Stage::Attack; }          // retrigger from current level: click-free
    void noteOff() noexcept { if (stage != Stage::Idle && stage != Stage::Steal) stage = Stage::Release; }
    void steal() noexcept { if (stage != Stage::Idle) stage = Stage::Steal; }
    void reset() noexcept { stage = Stage::Idle; level = 0.0f; }

    float process() noexcept
    {
        switch (stage)
        {
            case Stage::Idle: return 0.0f;
            case Stage::Attack:
                level = 1.3f + (level - 1.3f) * attackCoef;
                if (level >= 1.0f) { level = 1.0f; stage = Stage::Decay; }
                break;
            case Stage::Decay:
                level = sustain + (level - sustain) * decayCoef;
                if (std::abs (level - sustain) < 1.0e-4f) { level = sustain; stage = Stage::Sustain; }
                break;
            case Stage::Sustain: level = sustain; break;
            case Stage::Release:
                level *= releaseCoef;
                if (level < 1.0e-4f) { level = 0.0f; stage = Stage::Idle; }
                break;
            case Stage::Steal:
                level *= stealCoef;
                if (level < 1.0e-3f) { level = 0.0f; stage = Stage::Idle; }
                break;
        }
        return level;
    }
    bool isActive() const noexcept { return stage != Stage::Idle; }
    bool isReleasing() const noexcept { return stage == Stage::Release || stage == Stage::Steal; }
    float value() const noexcept { return level; }
    Stage getStage() const noexcept { return stage; }

private:
    float coefFor (float seconds, float target, float span) const noexcept
    {
        // time for (target - level) to shrink from target to (target - 1) i.e. reach 1.0
        const float t = std::max (0.0005f, seconds) * sr;
        return std::exp (std::log (span / target) / t);
    }
    float sr = 48000.0f, level = 0.0f, sustain = 1.0f;
    float attackCoef = 0.99f, decayCoef = 0.999f, releaseCoef = 0.999f, stealCoef = 0.99f;
    Stage stage = Stage::Idle;
};
} // namespace natura
