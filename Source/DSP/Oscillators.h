// NATURA — band-limited oscillators and resonant physical primitives.
#pragma once
#include "Filters.h"

namespace natura::dsp
{
/** PolyBLEP oscillator: Sine, Triangle, Square, Saw. */
class BlepOscillator
{
public:
    enum Wave { Sine = 0, Triangle, Square, Saw };
    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; }
    void reset (float ph = 0.0f) noexcept { phase = ph; triState = 0.0f; }
    void setFrequency (float hz) noexcept { inc = clamp (hz, 0.0f, sr * 0.45f) / sr; }
    float process (int wave) noexcept
    {
        float y = 0.0f;
        switch (wave)
        {
            case Sine: y = std::sin (kTwoPi * phase); break;
            case Saw:  y = 2.0f * phase - 1.0f - blep (phase); break;
            case Square:
            case Triangle:
            {
                float sq = phase < 0.5f ? 1.0f : -1.0f;
                sq += blep (phase);
                float p2 = phase + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
                sq -= blep (p2);
                if (wave == Square) { y = sq; break; }
                triState = flushDenormal (inc * 4.0f * sq + (1.0f - 0.0005f) * triState);   // leaky integration
                y = triState;
                break;
            }
            default: break;
        }
        phase += inc; if (phase >= 1.0f) phase -= 1.0f;
        return y;
    }
private:
    float blep (float t) const noexcept
    {
        if (inc <= 0.0f) return 0.0f;
        if (t < inc) { t /= inc; return t + t - t * t - 1.0f; }
        if (t > 1.0f - inc) { t = (t - 1.0f) / inc; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
    float sr = 48000.0f, phase = 0.0f, inc = 0.0f, triState = 0.0f;
};

/** Two-pole resonant mode (impulse-invariant). Used for modal bodies, impacts, bubbles of fixed pitch. */
class ModalResonator
{
public:
    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; }
    /** decaySeconds = T60. */
    void set (float freqHz, float decaySeconds, float gain = 1.0f) noexcept
    {
        freq = clamp (freqHz, 5.0f, sr * 0.45f);
        const float r = std::exp (-6.9078f / (std::max (0.001f, decaySeconds) * sr));
        b1 = 2.0f * r * std::cos (kTwoPi * freq / sr);
        b2 = -r * r;
        sinTheta = std::sin (kTwoPi * freq / sr);
        g = gain * 0.5f;              // band-pass form (1 - z^-2): unit impulse -> decaying cosine of amplitude 'gain', no DC gain
        amp = gain;
    }
    void reset() noexcept { y1 = y2 = x1 = x2 = 0.0f; }
    float process (float x) noexcept
    {
        const float y = (x - x2) * g + b1 * y1 + b2 * y2;
        x2 = x1; x1 = x;
        y2 = y1; y1 = flushDenormal (y);
        return y;
    }
    /** Adds energy directly (strike). */
    void strike (float v) noexcept { y1 += v * amp * sinTheta; }
    float frequency() const noexcept { return freq; }
    bool isSilent() const noexcept { return std::abs (y1) + std::abs (y2) < 1.0e-6f; }
private:
    float sr = 48000.0f, freq = 440.0f, b1 = 0, b2 = 0, g = 0, amp = 1, sinTheta = 0.05f, y1 = 0, y2 = 0, x1 = 0, x2 = 0;
};

/** Bank of modes sharing an input. Ratios / decays / gains define a material. */
template <int N>
class ModalBank
{
public:
    void prepare (double sampleRate) noexcept { for (auto& m : modes) m.prepare (sampleRate); }
    void reset() noexcept { for (auto& m : modes) m.reset(); }
    void configure (float baseHz, const float* ratios, const float* decays, const float* gains, int count,
                    float decayScale, float damping) noexcept
    {
        active = std::min (count, N);
        for (int i = 0; i < active; ++i)
        {
            // Damping shortens higher modes progressively (material internal friction).
            const float dampFactor = 1.0f / (1.0f + damping * 6.0f * (ratios[i] - 1.0f) / std::max (1.0f, ratios[active - 1]));
            modes[(size_t) i].set (baseHz * ratios[i], decays[i] * decayScale * dampFactor, gains[i]);
        }
    }
    float process (float x) noexcept
    {
        float y = 0.0f;
        for (int i = 0; i < active; ++i) y += modes[(size_t) i].process (x);
        return y;
    }
    int size() const noexcept { return active; }
private:
    std::array<ModalResonator, (size_t) N> modes;
    int active = 0;
};

/** Contact exciter: Hertz-like half-sine force pulse + roughness noise. Duration in ms. */
class ImpactExciter
{
public:
    void prepare (double sampleRate, uint32_t seed) noexcept { sr = (float) sampleRate; rng.setSeed (seed); }
    void trigger (float force, float durationMs, float roughness) noexcept
    {
        len = std::max (2, (int) (durationMs * 0.001f * sr));
        pos = 0; amp = force; rough = roughness;
    }
    bool active() const noexcept { return pos < len; }
    float process() noexcept
    {
        if (pos >= len) return 0.0f;
        const float t = (float) pos / (float) len;
        const float pulse = std::sin (kPi * t);
        ++pos;
        return amp * (pulse * pulse * (1.0f - rough) + rough * pulse * rng.bipolar());
    }
private:
    Rng rng;
    float sr = 48000.0f, amp = 0, rough = 0;
    int len = 0, pos = 0;
};

/** Pool of decaying, optionally chirping sinusoids — used for bubbles (Minnaert), micro-resonances and grains. */
template <int N>
class ChirpPool
{
public:
    struct Partial { float phase = 0, freq = 0, rise = 0, amp = 0, decay = 0, pan = 0; bool on = false; };
    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; clear(); }
    void clear() noexcept { for (auto& p : parts) p.on = false; }
    /** freq in Hz; riseHzPerSec linear chirp; t60 seconds; pan -1..1 */
    void spawn (float freq, float riseHzPerSec, float amp, float t60, float pan) noexcept
    {
        Partial* slot = nullptr; float quietest = 1.0e9f;
        for (auto& p : parts) { if (! p.on) { slot = &p; break; } if (p.amp < quietest) { quietest = p.amp; slot = &p; } }
        if (slot == nullptr) return;
        slot->on = true; slot->phase = 0.0f; slot->freq = std::min (freq, sr * 0.45f); slot->rise = riseHzPerSec / sr;
        slot->amp = amp; slot->decay = std::exp (-6.9078f / (std::max (0.002f, t60) * sr)); slot->pan = pan;
    }
    void process (float& l, float& r) noexcept
    {
        float sl = 0, sr2 = 0;
        for (auto& p : parts)
        {
            if (! p.on) continue;
            const float s = p.amp * fastSin (p.phase);
            p.phase += kTwoPi * p.freq / sr; if (p.phase > kTwoPi) p.phase -= kTwoPi;
            p.freq = clamp (p.freq + p.rise, 20.0f, sr * 0.45f);
            p.amp *= p.decay;
            if (p.amp < 1.0e-5f) p.on = false;
            const float pr = 0.5f + 0.5f * p.pan;
            sl += s * (1.0f - pr); sr2 += s * pr;
        }
        l += sl; r += sr2;
    }
    int activeCount() const noexcept { int c = 0; for (auto& p : parts) c += p.on ? 1 : 0; return c; }
private:
    std::array<Partial, (size_t) N> parts;
    float sr = 48000.0f;
};
} // namespace natura::dsp
