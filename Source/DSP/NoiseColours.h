// NATURA — coloured noise generators.
#pragma once
#include "Filters.h"

namespace natura::dsp
{
/** Produces White, Pink, Brown, Blue, Violet, Digital and Organic noise from one RNG. */
class ColouredNoise
{
public:
    enum Type { White = 0, Pink, Brown, Blue, Violet, Digital, Organic, NumTypes };

    void prepare (double sampleRate, uint32_t seed) noexcept
    {
        sr = (float) sampleRate;
        rng.setSeed (seed);
        organicBp.prepare (sampleRate); organicBp.setMode (SVF::Mode::BandPass);
        organicWalk.prepare (sampleRate); organicWalk.seed (seed ^ 0x55u); organicWalk.setRate (0.7f);
        reset();
    }
    void reset() noexcept
    {
        b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0f; brown = 0.0f; prevPink = 0.0f; prevWhite = 0.0f;
        holdValue = 0.0f; holdPhase = 0.0f; organicBp.reset();
    }
    /** For Digital: rate of sample-and-hold (Hz) and bit depth. */
    void setDigital (float holdHz, int bits) noexcept { holdInc = clamp (holdHz, 50.0f, sr) / sr; quant = (float) (1 << clamp (bits, 2, 16)); }

    float white() noexcept { return rng.bipolar(); }

    float pink() noexcept
    {   // Paul Kellet's refined pink filter
        const float w = white();
        b0 = 0.99886f * b0 + w * 0.0555179f;  b1 = 0.99332f * b1 + w * 0.0750759f;
        b2 = 0.96900f * b2 + w * 0.1538520f;  b3 = 0.86650f * b3 + w * 0.3104856f;
        b4 = 0.55000f * b4 + w * 0.5329522f;  b5 = -0.7616f * b5 - w * 0.0168980f;
        const float p = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
        b6 = w * 0.115926f;
        return p * 0.11f;
    }

    float next (int type) noexcept
    {
        switch (type)
        {
            case White: return white();
            case Pink:  return pink();
            case Brown:
            {
                brown = flushDenormal ((brown + 0.02f * white()) * 0.998f);
                return brown * 3.5f;
            }
            case Blue:
            {
                const float p = pink();
                const float d = (p - prevPink) * 2.5f; prevPink = p; return d;
            }
            case Violet:
            {
                const float w = white();
                const float d = (w - prevWhite) * 0.5f; prevWhite = w; return d;
            }
            case Digital:
            {
                holdPhase += holdInc;
                if (holdPhase >= 1.0f) { holdPhase -= 1.0f; holdValue = std::round (white() * quant * 0.5f) / (quant * 0.5f); }
                return holdValue;
            }
            case Organic:
            {
                // Band-limited noise whose resonance wanders slowly: a breathing, living texture.
                const float w = organicWalk.advance (1);
                organicBp.set (600.0f * std::exp2 (2.5f * w), 0.35f + 0.25f * (w * w));
                return organicBp.processBandNorm (pink() * 3.0f) * 1.5f + 0.15f * brownStep();
            }
            default: return white();
        }
    }

private:
    float brownStep() noexcept { brown = flushDenormal ((brown + 0.02f * white()) * 0.998f); return brown * 3.5f; }
    Rng rng;
    float sr = 48000.0f;
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, brown = 0, prevPink = 0, prevWhite = 0;
    float holdValue = 0, holdPhase = 0, holdInc = 0.25f, quant = 256.0f;
    SVF organicBp;
    RandomWalk organicWalk;
};
} // namespace natura::dsp
