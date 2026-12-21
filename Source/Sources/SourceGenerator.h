// NATURA — interface shared by the eight procedural source generators.
#pragma once
#include "../Core/Common.h"
#include "../Behaviour/BehaviourEngine.h"

namespace natura
{
/** Per control-block context handed to a generator. All values are already modulated. */
struct GenContext
{
    float noteHz = 261.63f;     // played pitch including pitch bend
    float noteRatio = 1.0f;     // noteHz / middle C: lets every model transpose its own physical scales
    float freqOct = 0.0f;       // source FREQUENCY control in octaves (model-specific meaning)
    float resonance = 0.3f;     // source RESONANCE control 0..1 (model-specific resonant behaviour)
    float micro = 0.0f;         // organic micro-modulation (-1..1) from MOD AMOUNT / MOD RATE
    float modAmount = 0.0f;
    float velocity = 1.0f;
    const float* phys = nullptr; // kNumPhys physical parameters (real units, see Parameters.cpp)
    const BehaviourState* beh = nullptr;
    float sampleRate = 48000.0f;

    float freqScale() const noexcept { return std::exp2 (freqOct + (beh ? beh->pitch : 0.0f)); }
    float intensity() const noexcept { return beh ? beh->intensity : 1.0f; }
    float speed() const noexcept { return beh ? beh->speed : 1.0f; }
};

class SourceGenerator
{
public:
    virtual ~SourceGenerator() = default;
    /** Allocate everything here; render() must never allocate. */
    virtual void prepare (double sampleRate, uint32_t seed) = 0;
    /** New note / event start. */
    virtual void start (const GenContext& ctx) = 0;
    /** Note released (models may switch to a release behaviour, e.g. landing). */
    virtual void stop() {}
    /** Discrete procedural event from the arpeggiator / event sequencer (one flap, one footstep, a drop...). */
    virtual void triggerEvent (float strength, const GenContext& ctx) = 0;
    /** Writes (overwrites) numSamples into l / r. */
    virtual void render (float* l, float* r, int numSamples, const GenContext& ctx) noexcept = 0;
};
} // namespace natura
