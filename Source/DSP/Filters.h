// NATURA — filter primitives (platform independent).
#pragma once
#include "../Core/Common.h"

namespace natura::dsp
{
/** Topology-preserving-transform state variable filter (Zavalishin / Simper).
    Stable under fast modulation, gives LP/BP/HP/Notch simultaneously. */
class SVF
{
public:
    enum class Mode : uint8_t { LowPass, BandPass, HighPass, Notch, Peak };

    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; reset(); update(); }
    void reset() noexcept { ic1 = ic2 = 0.0f; }
    void setMode (Mode m) noexcept { mode = m; }
    /** resonance 0..1 maps to Q 0.5 .. ~40 */
    void set (float cutoffHz, float resonance) noexcept
    {
        cutoff = clamp (cutoffHz, 10.0f, sr * 0.49f);
        const float q = 0.5f + resonance * resonance * 39.5f;
        k = 1.0f / q;
        update();
    }
    void setQ (float cutoffHz, float q) noexcept
    {
        cutoff = clamp (cutoffHz, 10.0f, sr * 0.49f);
        k = 1.0f / std::max (0.05f, q);
        update();
    }
    float process (float x) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = flushDenormal (2.0f * v1 - ic1);
        ic2 = flushDenormal (2.0f * v2 - ic2);
        lp = v2; bp = v1; hp = x - k * v1 - v2;
        switch (mode)
        {
            case Mode::LowPass:  return lp;
            case Mode::BandPass: return bp;
            case Mode::HighPass: return hp;
            case Mode::Notch:    return lp + hp;
            case Mode::Peak:     return lp - hp;
        }
        return lp;
    }
    /** Band-pass normalised to unity peak gain (useful for resonant noise excitation). */
    float processBandNorm (float x) noexcept { process (x); return bp * k; }
    float lowpass() const noexcept { return lp; }
    float bandpass() const noexcept { return bp; }
    float highpass() const noexcept { return hp; }

private:
    void update() noexcept
    {
        const float g = std::tan (kPi * cutoff / sr);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    float sr = 48000.0f, cutoff = 1000.0f, k = 1.4f;
    float a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0, lp = 0, bp = 0, hp = 0;
    Mode mode = Mode::LowPass;
};

/** One-pole low pass / high pass. */
class OnePole
{
public:
    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; }
    void setCutoff (float hz) noexcept { a = std::exp (-kTwoPi * clamp (hz, 1.0f, sr * 0.49f) / sr); }
    void reset (float v = 0.0f) noexcept { z = v; }
    float lowpass (float x) noexcept { z = flushDenormal (x + a * (z - x)); return z; }
    float highpass (float x) noexcept { return x - lowpass (x); }
private:
    float sr = 48000.0f, a = 0.0f, z = 0.0f;
};

class DCBlocker
{
public:
    void reset() noexcept { x1 = y1 = 0.0f; }
    float process (float x) noexcept { const float y = x - x1 + 0.9975f * y1; x1 = x; y1 = flushDenormal (y); return y; }
private:
    float x1 = 0, y1 = 0;
};

/** Envelope follower with separate attack / release. */
class EnvelopeFollower
{
public:
    void prepare (double sampleRate, float attackMs, float releaseMs) noexcept
    {
        att = std::exp (-1.0f / (0.001f * attackMs * (float) sampleRate));
        rel = std::exp (-1.0f / (0.001f * releaseMs * (float) sampleRate));
    }
    float process (float x) noexcept
    {
        const float a = std::abs (x);
        env = flushDenormal (a > env ? a + att * (env - a) : a + rel * (env - a));
        return env;
    }
    float value() const noexcept { return env; }
    void reset() noexcept { env = 0.0f; }
private:
    float att = 0.9f, rel = 0.999f, env = 0.0f;
};
} // namespace natura::dsp
