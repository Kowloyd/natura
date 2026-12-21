// NATURA — SOURCE 04: INSECTS & ORGANISMS
//
//  * Wing-beat buzz: each wing stroke is a pressure pulse → harmonic-rich tone at the wing-beat frequency
//    (mosquito ≈ 600 Hz, bee ≈ 230 Hz, fly ≈ 190 Hz). Generated additively and band-limited (Chebyshev
//    recursion, harmonics above Nyquist dropped) with a spectral roll-off set by Buzz Harmonics.
//  * Thorax / body resonance: band-pass formant whose frequency falls with Body Size.
//  * Swarm: 1–6 individuals per voice with their own detune, wander (random-walk flight manoeuvres) and position.
//  * Flutter: AM irregularity; below ~40 Hz wing beat the model crossfades into butterfly/moth flapping
//    (noisy per-stroke air pulses instead of a tone).
//  * Proximity: level + air absorption (low-pass) + spatial width.
//  * Stridulation: cricket / cicada chirps — carrier pulses at "tooth" syllable rate gated by Chirp Rate.
//  * Organic texture: micro-clicks of mandibles / legs.
#pragma once
#include "SourceGenerator.h"
#include "../DSP/NoiseColours.h"
#include "../DSP/Oscillators.h"

namespace natura
{
class InsectsOrganisms final : public SourceGenerator
{
public:
    static constexpr int kMaxIndividuals = 6;
    static constexpr int kMaxHarmonics = 24;

    void prepare (double sampleRate, uint32_t seed) override
    {
        sr = (float) sampleRate; rng.setSeed (seed);
        for (int k = 0; k < kMaxIndividuals; ++k)
        {
            auto& b = bugs[k];
            b.wander.prepare (sampleRate); b.wander.seed (seed + 101u * (uint32_t) k); b.wander.setRate (1.5f);
            b.flutter.prepare (sampleRate); b.flutter.seed (seed + 307u * (uint32_t) k); b.flutter.setRate (12.0f);
            b.panWalk.prepare (sampleRate); b.panWalk.seed (seed + 709u * (uint32_t) k); b.panWalk.setRate (0.3f);
            b.detune = 1.0f + 0.06f * rng.bipolar(); b.phase = rng.uniform();
        }
        noise.prepare (sampleRate, seed ^ 0x71u);
        body.prepare (sampleRate); body.setMode (dsp::SVF::Mode::BandPass);
        flapFilter.prepare (sampleRate); flapFilter.setMode (dsp::SVF::Mode::BandPass);
        airL.prepare (sampleRate); airR.prepare (sampleRate);
        clicks.prepare (sampleRate);
    }
    void start (const GenContext&) override { chirpPhase = 0.0f; sylPhase = 0.0f; }
    void triggerEvent (float strength, const GenContext&) override
    {
        // A sudden manoeuvre: frequency jump + loudness spike on all individuals.
        for (auto& b : bugs) b.kick = clamp (strength, 0.0f, 1.5f);
    }

    void render (float* l, float* r, int n, const GenContext& ctx) noexcept override
    {
        const float* p = ctx.phys;
        const float wingBeat = p[0], bodySize = p[1], harmonics = p[2], swarm = p[3], flutterAmt = p[4];
        const float proximity = p[5], stridul = p[6], chirpRate = p[7], texture = p[8], wanderAmt = p[9];
        const float fs = ctx.freqScale();
        const int count = 1 + (int) std::lround (swarm * (kMaxIndividuals - 1));
        const float baseHz = wingBeat * fs * ctx.noteRatio;
        const float rolloff = 2.4f - 1.8f * harmonics;                  // amplitude ∝ k^-rolloff
        {
            float e = 0.0f;
            for (int h = 1; h <= kMaxHarmonics; ++h) { hg[(size_t) h] = std::pow ((float) h, -rolloff); e += hg[(size_t) h] * hg[(size_t) h]; }
            const float norm = 0.7f / std::sqrt (e);
            for (int h = 1; h <= kMaxHarmonics; ++h) hg[(size_t) h] *= norm;
        }
        const float butterfly = clamp ((40.0f - baseHz) / 25.0f, 0.0f, 1.0f);
        const float inten = ctx.intensity();
        const float amp = (0.15f + 0.85f * proximity) * (0.4f + 0.8f * inten) * ctx.velocity / std::sqrt ((float) count);

        body.setQ (std::min (sr * 0.45f, (700.0f + (1.0f - bodySize) * 5200.0f) * std::sqrt (fs)), 1.0f + ctx.resonance * 8.0f);
        flapFilter.setQ (std::min (sr * 0.45f, (1200.0f + (1.0f - bodySize) * 2500.0f) * std::sqrt (fs)), 0.8f);
        const float airCut = std::min (sr * 0.45f, 1800.0f + proximity * proximity * 18000.0f);
        airL.setCutoff (airCut); airR.setCutoff (airCut);

        for (int k = 0; k < count; ++k)
            bugs[k].wanderOffset = bugs[k].wander.advance (n);        // control-rate manoeuvres

        const float chirpHz = chirpRate * ctx.speed();
        const float sylHz = 35.0f + 30.0f * bodySize;                   // stridulatory syllable rate
        const float carrierHz = std::min (sr * 0.4f, 4200.0f * fs * std::sqrt (ctx.noteRatio));
        const float clickRate = texture * 140.0f * (0.3f + inten);

        for (int i = 0; i < n; ++i)
        {
            float sl = 0.0f, srr = 0.0f;
            const float flapNoise = butterfly > 0.0f ? flapFilter.processBandNorm (noise.pink() * 3.0f) : 0.0f;
            for (int k = 0; k < count; ++k)
            {
                auto& b = bugs[k];
                const float f = baseHz * b.detune * (1.0f + wanderAmt * 0.12f * b.wanderOffset + 0.05f * b.kick + 0.02f * ctx.micro);
                b.phase += f / sr; if (b.phase >= 1.0f) b.phase -= 1.0f;
                const float th = kTwoPi * b.phase;
                const float s1 = std::sin (th), c1 = std::cos (th);
                // band-limited harmonic series via sin(kθ) recursion
                float tone = 0.0f;
                if (butterfly < 1.0f)
                {
                    const int maxK = std::min (kMaxHarmonics, std::max (1, (int) (sr * 0.45f / std::max (1.0f, f))));
                    float sPrev = 0.0f, sCur = s1; const float twoC = 2.0f * c1;
                    for (int h = 1; h <= maxK; ++h)
                    {
                        tone += sCur * hg[(size_t) h];
                        const float sNext = twoC * sCur - sPrev; sPrev = sCur; sCur = sNext;
                    }
                    tone *= (1.0f - butterfly);
                }
                // butterfly / moth flaps: noisy pulse per stroke
                if (butterfly > 0.0f)
                {
                    const float e = std::pow (std::max (0.0f, s1), 3.0f);
                    tone += flapNoise * e * butterfly * 2.0f;
                }
                const float am = 1.0f + flutterAmt * 0.6f * b.flutter.advance (1);
                const float v = tone * am * (1.0f + b.kick);
                b.kick *= 0.9995f;
                const float pan = clamp (b.panWalk.advance (1) * (0.2f + 0.7f * swarm), -1.0f, 1.0f);
                sl += v * (0.5f - 0.5f * pan); srr += v * (0.5f + 0.5f * pan);
            }
            // thorax resonance on the mono sum
            const float mono = 0.5f * (sl + srr);
            const float res = body.processBandNorm (mono) * (1.5f + ctx.resonance * 2.0f);
            sl = (sl * (1.0f - 0.5f * ctx.resonance) + res) * amp;
            srr = (srr * (1.0f - 0.5f * ctx.resonance) + res) * amp;

            // stridulation
            if (stridul > 0.0f)
            {
                chirpPhase += chirpHz / sr; if (chirpPhase >= 1.0f) chirpPhase -= 1.0f;
                sylPhase += sylHz / sr; if (sylPhase >= 1.0f) sylPhase -= 1.0f;
                carPhase += carrierHz / sr; if (carPhase >= 1.0f) carPhase -= 1.0f;
                const float gate = chirpPhase < 0.4f ? std::sin (kPi * chirpPhase / 0.4f) : 0.0f;
                const float syl = std::pow (std::max (0.0f, std::sin (kTwoPi * sylPhase)), 6.0f);
                const float st = std::sin (kTwoPi * carPhase) * syl * gate * stridul * 0.35f * ctx.velocity * (0.4f + inten);
                sl += st; srr += st;
            }
            if (rng.uniform() < clickRate / sr)
                clicks.spawn (rng.range (1200.0f, 6500.0f), rng.bipolar() * 2000.0f, texture * rng.range (0.03f, 0.1f), rng.range (0.003f, 0.01f), rng.bipolar() * 0.7f);
            clicks.process (sl, srr);
            l[i] = airL.lowpass (sl); r[i] = airR.lowpass (srr);
        }
    }

private:
    std::array<float, kMaxHarmonics + 1> hg {};

    struct Bug { float phase = 0, detune = 1, wanderOffset = 0, kick = 0; RandomWalk wander, flutter, panWalk; };
    std::array<Bug, kMaxIndividuals> bugs;
    float sr = 48000.0f, chirpPhase = 0, sylPhase = 0, carPhase = 0;
    Rng rng;
    dsp::ColouredNoise noise;
    dsp::SVF body, flapFilter;
    dsp::OnePole airL, airR;
    dsp::ChirpPool<16> clicks;
};
} // namespace natura
