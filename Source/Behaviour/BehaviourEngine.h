// NATURA — Behaviour Engine: multi-stage physical / biological event state machine.
// Each procedural source owns a stage table (e.g. Bird flight: Takeoff → Acceleration → Flight → Turning →
// Deceleration → Landing). The engine produces smoothed macro controls (intensity, speed, pitch, motion)
// consumed by the source's physical model, with per-event variation, randomness and transition smoothing.
#pragma once
#include "../Core/Common.h"

namespace natura
{
struct BehaviourStageDef
{
    const char* name;
    float duration;   // seconds at speed 1, duration 1
    float intensity;  // 0..1 target
    float speed;      // rate multiplier target (flap rate, step rate, gust rate...)
    float pitch;      // octave offset target
    float motion;     // -1..1 spatial motion target (turning, fly-by)
    bool  optional;   // skipped by the "Short" sequence
    bool  sustain;    // held while the note is down in "Hold & Release" mode
};

struct BehaviourTable { const BehaviourStageDef* stages; int count; };

/** Returns the stage table for source index 0..7. */
inline BehaviourTable behaviourTableFor (int source) noexcept
{
    static const BehaviourStageDef birds[] = {
        { "TAKEOFF", 0.7f, 1.00f, 1.55f, 0.10f, 0.0f, false, false },
        { "ACCELERATION", 0.9f, 0.85f, 1.25f, 0.05f, 0.1f, true, false },
        { "FLIGHT", 2.5f, 0.55f, 1.00f, 0.00f, 0.0f, false, true },
        { "TURNING", 1.2f, 0.70f, 0.90f, 0.00f, 0.8f, true, false },
        { "DECELERATION", 0.8f, 0.45f, 0.70f, -0.05f, 0.2f, true, false },
        { "LANDING", 0.6f, 0.90f, 1.35f, 0.05f, 0.0f, false, false } };
    static const BehaviourStageDef animal[] = {
        { "START", 0.5f, 0.50f, 0.60f, 0.0f, 0.0f, true, false },
        { "WALK", 2.0f, 0.60f, 1.00f, 0.0f, 0.0f, false, true },
        { "RUN", 2.0f, 0.90f, 2.00f, 0.0f, 0.3f, true, false },
        { "JUMP", 0.6f, 1.00f, 1.20f, 0.0f, 0.0f, true, false },
        { "SLOW", 1.0f, 0.50f, 0.70f, 0.0f, 0.0f, true, false },
        { "STOP", 0.5f, 0.30f, 0.30f, 0.0f, 0.0f, false, false } };
    static const BehaviourStageDef human[] = {
        { "IDLE", 1.0f, 0.30f, 0.50f, 0.0f, 0.0f, true, false },
        { "WALK", 2.5f, 0.60f, 1.00f, 0.0f, 0.0f, false, true },
        { "RUN", 2.0f, 0.90f, 1.80f, 0.0f, 0.2f, true, false },
        { "STOP", 0.4f, 0.80f, 0.60f, 0.0f, 0.0f, false, false },
        { "RECOVER", 1.5f, 0.30f, 0.40f, 0.0f, 0.0f, true, false } };
    static const BehaviourStageDef insects[] = {
        { "APPROACH", 1.0f, 0.50f, 1.00f, 0.05f, -0.8f, true, false },
        { "HOVER", 2.0f, 0.70f, 1.00f, 0.00f, 0.0f, false, true },
        { "FLY-BY", 1.0f, 0.90f, 1.20f, 0.10f, 0.8f, true, false },
        { "DEPART", 1.2f, 0.40f, 1.00f, -0.05f, 1.0f, false, false } };
    static const BehaviourStageDef water[] = {
        { "ONSET", 0.5f, 0.40f, 0.80f, 0.0f, 0.0f, false, false },
        { "BUILD", 1.0f, 0.70f, 1.00f, 0.0f, 0.0f, true, false },
        { "STEADY", 2.5f, 0.60f, 1.00f, 0.0f, 0.0f, false, true },
        { "SURGE", 1.0f, 1.00f, 1.40f, 0.0f, 0.3f, true, false },
        { "CALM", 1.5f, 0.30f, 0.60f, 0.0f, 0.0f, false, false } };
    static const BehaviourStageDef wind[] = {
        { "RISE", 1.5f, 0.40f, 0.80f, 0.0f, -0.3f, false, false },
        { "GUST", 1.0f, 1.00f, 1.40f, 0.1f, 0.5f, true, false },
        { "SUSTAIN", 3.0f, 0.60f, 1.00f, 0.0f, 0.0f, false, true },
        { "LULL", 1.5f, 0.30f, 0.70f, -0.1f, -0.4f, true, false },
        { "FADE", 2.0f, 0.15f, 0.50f, -0.1f, 0.0f, false, false } };
    static const BehaviourStageDef earth[] = {
        { "DISTURB", 0.4f, 1.00f, 1.40f, 0.0f, 0.0f, false, false },
        { "MOVEMENT", 2.5f, 0.60f, 1.00f, 0.0f, 0.0f, false, true },
        { "SETTLE", 1.5f, 0.25f, 0.50f, 0.0f, 0.0f, false, false } };
    static const BehaviourStageDef organic[] = {
        { "BIRTH", 1.5f, 0.30f, 0.60f, -0.1f, 0.0f, false, false },
        { "GROWTH", 2.0f, 0.70f, 1.00f, 0.0f, 0.3f, true, false },
        { "MUTATION", 3.0f, 0.80f, 1.30f, 0.1f, -0.3f, false, true },
        { "DECAY", 2.5f, 0.30f, 0.60f, -0.2f, 0.0f, false, false } };

    switch (source)
    {
        case 0: return { birds, 6 };   case 1: return { animal, 6 };  case 2: return { human, 5 };
        case 3: return { insects, 4 }; case 4: return { water, 5 };   case 5: return { wind, 5 };
        case 6: return { earth, 3 };   default: return { organic, 4 };
    }
}

struct BehaviourState
{
    float intensity = 1.0f, speed = 1.0f, pitch = 0.0f, motion = 0.0f;
    int   stage = -1;           // index into table, -1 = inactive/off
    bool  stageChanged = false; // true for the block in which a new stage starts
    float progress = 0.0f;      // 0..1 within the current stage
    bool  finished = false;     // whole event completed (One-Shot / after release)
};

class BehaviourEngine
{
public:
    enum Mode { Off = 0, OneShot, Loop, HoldRelease };
    enum Sequence { Full = 0, Short, Reverse, RandomOrder };
    struct Settings
    {
        int mode = HoldRelease; float speed = 1.0f, intensity = 0.7f, duration = 1.0f;
        float randomness = 0.3f, variation = 0.3f, transition = 0.3f; int sequence = Full;
    };

    void prepare (double sampleRate, int sourceIndex) noexcept
    {
        sr = (float) sampleRate; table = behaviourTableFor (sourceIndex);
        for (auto* s : { &sInt, &sSpeed, &sPitch, &sMotion }) s->prepare (sampleRate, 300.0f);
    }

    void start (uint32_t seed, const Settings& s) noexcept
    {
        rng.setSeed (seed);
        buildOrder (s.sequence);
        // per-event variation: one random offset per macro, fixed for the whole event
        varInt = rng.bipolar() * s.variation * 0.3f;
        varSpeed = rng.bipolar() * s.variation * 0.35f;
        varPitch = rng.bipolar() * s.variation * 0.15f;
        releasing = false; finished = false;
        orderPos = 0; enterStage (s);
        sInt.reset (state.intensity * 0.5f); sSpeed.reset (1.0f); sPitch.reset (0.0f); sMotion.reset (0.0f);
    }

    void release() noexcept { releasing = true; }
    /** External trigger (Event Sequencer "Behaviour Stage" mode): jump to the next stage immediately. */
    void forceAdvance (const Settings& s) noexcept { stageTime = stageLength; advanceStage (s); }

    const BehaviourState& process (int numSamples, const Settings& s) noexcept
    {
        state.stageChanged = false;
        if (s.mode == Off || table.count == 0)
        {
            state = {}; state.intensity = s.intensity; state.stage = -1; state.finished = releasing;
            return state;
        }
        const float dt = (float) numSamples / sr;
        stageTime += dt * std::max (0.05f, s.speed);

        const BehaviourStageDef& def = table.stages[order[(size_t) orderPos]];
        const bool holdHere = def.sustain && s.mode == HoldRelease && ! releasing;
        if (holdHere) { if (stageTime >= stageLength) stageTime = std::fmod (stageTime, stageLength); }
        else if (stageTime >= stageLength && ! finished) advanceStage (s);

        // Within-stage organic randomness (slow wander around the target).
        wander += (rng.bipolar() * 0.6f - wander) * std::min (1.0f, dt * 2.0f);
        const BehaviourStageDef& cur = table.stages[order[(size_t) orderPos]];
        const float rnd = s.randomness * wander;
        const float tgtInt = finished ? 0.0f : clamp (cur.intensity * s.intensity * 1.3f + varInt + rnd * 0.25f, 0.0f, 1.0f);
        const float tgtSpeed = std::max (0.1f, cur.speed * (1.0f + varSpeed + rnd * 0.2f));
        const float tgtPitch = cur.pitch + varPitch + rnd * 0.05f;
        const float tgtMotion = clamp (cur.motion + rnd * 0.3f, -1.0f, 1.0f);

        const float tc = std::max (0.01f, s.transition) * 1000.0f;
        for (auto* sm : { &sInt, &sSpeed, &sPitch, &sMotion }) sm->prepare (sr, tc);
        sInt.setTarget (tgtInt); sSpeed.setTarget (tgtSpeed); sPitch.setTarget (tgtPitch); sMotion.setTarget (tgtMotion);
        state.intensity = sInt.advance (numSamples);
        state.speed = sSpeed.advance (numSamples);
        state.pitch = sPitch.advance (numSamples);
        state.motion = sMotion.advance (numSamples);
        state.stage = order[(size_t) orderPos];
        state.progress = clamp (stageTime / stageLength, 0.0f, 1.0f);
        state.finished = finished && state.intensity < 0.02f;
        state.stageChanged = pendingChange; pendingChange = false;
        return state;
    }

    const BehaviourState& current() const noexcept { return state; }
    const char* stageName (int idx) const noexcept { return (idx >= 0 && idx < table.count) ? table.stages[idx].name : ""; }
    int numStages() const noexcept { return table.count; }

private:
    void buildOrder (int sequence) noexcept
    {
        orderLen = 0;
        for (int i = 0; i < table.count; ++i)
            if (! (sequence == Short && table.stages[i].optional)) order[(size_t) orderLen++] = i;
        if (sequence == Reverse) std::reverse (order.begin(), order.begin() + orderLen);
        if (sequence == RandomOrder && orderLen > 3)
            for (int i = orderLen - 2; i > 1; --i) std::swap (order[(size_t) i], order[(size_t) (1 + rng.integer (i))]);  // keep first & last
    }

    void enterStage (const Settings& s) noexcept
    {
        const auto& def = table.stages[order[(size_t) orderPos]];
        stageLength = std::max (0.05f, def.duration * s.duration * (1.0f + s.randomness * 0.5f * rng.bipolar()));
        stageTime = 0.0f;
        pendingChange = true;
    }

    void advanceStage (const Settings& s) noexcept
    {
        if (orderPos + 1 < orderLen) { ++orderPos; enterStage (s); return; }
        if (s.mode == Loop && ! releasing) { orderPos = 0; enterStage (s); return; }
        finished = true;
        stageTime = stageLength;
    }

    float sr = 48000.0f;
    BehaviourTable table { nullptr, 0 };
    std::array<int, 8> order {};
    int orderLen = 0, orderPos = 0;
    float stageTime = 0.0f, stageLength = 1.0f, wander = 0.0f;
    float varInt = 0, varSpeed = 0, varPitch = 0;
    bool releasing = false, finished = false, pendingChange = false;
    Smoother sInt, sSpeed, sPitch, sMotion;
    Rng rng;
    BehaviourState state;
};
} // namespace natura
