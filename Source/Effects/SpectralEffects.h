// NATURA — SPECTRAL MORPH and SPECTRAL DISTORTION (STFT 1024, 75 % overlap).
#pragma once
#include "Effect.h"
#include "../DSP/FFT.h"

namespace natura
{
//==============================================================================
/** Spectral interpolation between the live spectrum and a "spectral memory" (time-smeared or frozen),
    harmonic transformation (bin-stretch), spectral movement (modulated stretch) and spectral freeze. */
class SpectralMorph final : public Effect
{
public:
    using Effect::Effect;
    static constexpr int kOrder = 10;
    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        for (auto& c : ch)
        {
            c.stft.prepare (kOrder);
            const size_t bins = (size_t) c.stft.fftSize() / 2 + 1;
            c.memory.assign (bins, 0.0f); c.phaseAcc.assign (bins, 0.0f); c.scratch.assign (bins, 0.0f);
        }
        rng.setSeed (0x5B3Fu);
    }
    void reset() override { for (auto& c : ch) { c.stft.reset(); std::fill (c.memory.begin(), c.memory.end(), 0.0f); } }
    int latencySamples() const noexcept override { return 1 << kOrder; }

    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext&) noexcept override
    {
        morph = P (ps, 0); stretch = P (ps, 1); movement = P (ps, 2); smear = P (ps, 3); freeze = PI (ps, 4) == 1; tilt = P (ps, 5);
        lfoPhase += (0.02 + movement * 1.5) * n / sr; lfoPhase -= std::floor (lfoPhase);
        stretchNow = stretch * std::exp2 (movement * 0.6f * std::sin (kTwoPi * (float) lfoPhase));
        for (int i = 0; i < n; ++i)
        {
            l[i] = ch[0].stft.process (l[i], [this] (std::complex<float>* X, int bins) { spectral (ch[0], X, bins); });
            r[i] = ch[1].stft.process (r[i], [this] (std::complex<float>* X, int bins) { spectral (ch[1], X, bins); });
        }
    }

private:
    struct Chan { dsp::STFT stft; std::vector<float> memory, phaseAcc, scratch; };

    void spectral (Chan& c, std::complex<float>* X, int bins) noexcept
    {
        const float smearCoef = 0.5f + 0.495f * std::pow (smear, 0.5f);
        const int N = c.stft.fftSize(), hop = c.stft.hopSize();
        for (int k = 0; k < bins; ++k)
        {
            const float mag = std::abs (X[k]);
            if (! freeze) c.memory[(size_t) k] = c.memory[(size_t) k] * smearCoef + mag * (1.0f - smearCoef);
            c.scratch[(size_t) k] = mag;
        }
        for (int k = 1; k < bins; ++k)
        {
            // harmonic transformation: read memory at k / stretch (linear interpolation)
            const float src = (float) k / stretchNow;
            const int j = (int) src; const float f = src - (float) j;
            float target = 0.0f;
            if (j + 1 < bins) target = c.memory[(size_t) j] * (1.0f - f) + c.memory[(size_t) j + 1] * f;
            float mag = lerp (c.scratch[(size_t) k], target, morph);
            const float tg = std::pow ((float) k / (float) (bins / 8), tilt * 0.6f);
            mag *= clamp (tg, 0.05f, 8.0f);
            float ph;
            if (freeze)
            {   // advance at the bin's expected rate with slight randomisation (avoids the metallic "frozen phase" sound)
                c.phaseAcc[(size_t) k] += kTwoPi * (float) k * (float) hop / (float) N + 0.3f * rng.bipolar();
                c.phaseAcc[(size_t) k] = std::fmod (c.phaseAcc[(size_t) k], kTwoPi);
                ph = c.phaseAcc[(size_t) k];
            }
            else { ph = std::arg (X[k]); c.phaseAcc[(size_t) k] = ph; }
            X[k] = std::polar (mag, ph);
        }
        X[0] = 0.0f;
    }

    std::array<Chan, 2> ch;
    float morph = 0.5f, stretch = 1.0f, movement = 0.2f, smear = 0.5f, tilt = 0.0f, stretchNow = 1.0f;
    bool freeze = false;
    double lfoPhase = 0.0;
    Rng rng;
};

//==============================================================================
/** Non-linear spectral processing: per-bin saturation, harmonic destruction (bin dropout / phase scramble /
    magnitude quantisation), spectral fold (mirror), dynamic spectral compression / expansion, tilt. */
class SpectralDistortion final : public Effect
{
public:
    using Effect::Effect;
    static constexpr int kOrder = 10;
    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        for (auto& c : ch) { c.stft.prepare (kOrder); c.mags.assign ((size_t) c.stft.fftSize() / 2 + 1, 0.0f); }
        rng.setSeed (0xD157u);
    }
    void reset() override { for (auto& c : ch) c.stft.reset(); }
    int latencySamples() const noexcept override { return 1 << kOrder; }

    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext&) noexcept override
    {
        drive = P (ps, 0); destroy = P (ps, 1); fold = P (ps, 2); dynamics = P (ps, 3); tilt = P (ps, 4);
        for (int i = 0; i < n; ++i)
        {
            l[i] = ch[0].stft.process (l[i], [this] (std::complex<float>* X, int bins) { spectral (ch[0], X, bins); });
            r[i] = ch[1].stft.process (r[i], [this] (std::complex<float>* X, int bins) { spectral (ch[1], X, bins); });
        }
    }
private:
    struct Chan { dsp::STFT stft; std::vector<float> mags; };
    void spectral (Chan& c, std::complex<float>* X, int bins) noexcept
    {
        float peak = 1.0e-9f;
        for (int k = 0; k < bins; ++k) { c.mags[(size_t) k] = std::abs (X[k]); peak = std::max (peak, c.mags[(size_t) k]); }
        const float g = 1.0f + drive * 24.0f, norm = 1.0f / fastTanh (g);
        const float gamma = 1.0f - dynamics * 0.7f;
        const int foldPoint = std::max (2, bins - 1);
        for (int k = 1; k < bins; ++k)
        {
            float m = c.mags[(size_t) k] / peak;
            if (fold > 0.0f) m += fold * c.mags[(size_t) (foldPoint - k)] / peak;
            m = std::pow (m, gamma);
            m = fastTanh (m * g) * norm;
            const float tg = std::pow ((float) k / (float) (bins / 8), tilt * 0.6f);
            m *= clamp (tg, 0.05f, 8.0f);
            float ph = std::arg (X[k]);
            if (destroy > 0.0f)
            {
                const float u = rng.uniform();
                if (u < destroy * 0.35f) m = 0.0f;                              // bin dropout
                else if (u < destroy * 0.6f) ph = kPi * rng.bipolar();           // phase scramble
                const float steps = 2.0f + (1.0f - destroy) * 30.0f;            // magnitude quantisation
                m = std::round (m * steps) / steps;
            }
            X[k] = std::polar (m * peak * 0.7f, ph);
        }
        X[0] = 0.0f;
    }
    std::array<Chan, 2> ch;
    float drive = 0.4f, destroy = 0, fold = 0, dynamics = 0, tilt = 0;
    Rng rng;
};
} // namespace natura
