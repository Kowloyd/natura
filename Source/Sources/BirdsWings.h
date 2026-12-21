// NATURA — SOURCE 01: BIRDS & WINGS
//
// Physical model (per voice):
//  * Flap oscillator with separate downstroke (power stroke, ~55–65 % of the cycle) and upstroke.
//  * Downstroke: air pushed by the wing = broadband pressure pulse. Pink noise through a low-Q band-pass whose
//    centre depends on wing size (large wings → low "whoomp", small wings → high "fffp"). Pulse sharpness is set
//    by wing flexibility (flexible wings give softer, longer pulses with secondary trailing-edge flutter).
//  * Upstroke: feathers open and rub — high-passed friction noise + stochastic feather crackle micro-clicks
//    whose density follows Feather Density.
//  * Wing impacts: at the top of the upstroke wings can clap (takeoff / landing / high intensity).
//  * Body resonance: 3-mode modal body excited by each power stroke.
//  * Aerodynamic noise: continuous flow noise ∝ speed², turbulence-modulated.
//  * Two wings rendered separately; Wing Asymmetry offsets phase/amplitude/spectrum → natural stereo image.
//  * Flap–gliding: at low behaviour intensity real birds alternate flap bursts and glides; modelled with a
//    stochastic burst/glide gate.
#pragma once
#include "SourceGenerator.h"
#include "../DSP/NoiseColours.h"
#include "../DSP/Oscillators.h"

namespace natura
{
class BirdsWings final : public SourceGenerator
{
public:
    void prepare (double sampleRate, uint32_t seed) override
    {
        sr = (float) sampleRate; rng.setSeed (seed);
        for (int w = 0; w < 2; ++w)
        {
            wing[w].noise.prepare (sampleRate, seed + 11u * (uint32_t) (w + 1));
            wing[w].stroke.prepare (sampleRate); wing[w].stroke.setMode (dsp::SVF::Mode::BandPass);
            wing[w].feather.prepare (sampleRate); wing[w].feather.setMode (dsp::SVF::Mode::HighPass);
            wing[w].envSmooth.prepare (sampleRate);
        }
        aeroNoise.prepare (sampleRate, seed ^ 0xABCu);
        aeroFilter.prepare (sampleRate); aeroFilter.setMode (dsp::SVF::Mode::LowPass);
        turbulence.prepare (sampleRate); turbulence.seed (seed ^ 0x5Au); turbulence.setRate (5.0f);
        body.prepare (sampleRate); crackle.prepare (sampleRate);
        clap.prepare (sampleRate, seed ^ 0xC1u);
        clapFilter.prepare (sampleRate); clapFilter.setMode (dsp::SVF::Mode::BandPass);
        clapNoise.prepare (sampleRate, seed ^ 0xC2u);
    }

    void start (const GenContext& ctx) override
    {
        phase = rng.uniform() * 0.2f;
        glideGate = 1.0f; glideTimer = 0.0f; flapping = true;
        lastStage = -1;
        for (auto& w : wing) { w.envSmooth.reset (0.0f); w.prevEnv = 0.0f; }
        body.reset();
        (void) ctx;
    }

    void triggerEvent (float strength, const GenContext& ctx) override
    {
        // One forced power stroke + wing clap: restart the flap cycle at the top of the stroke.
        phase = 0.0f; forcedBoost = clamp (strength, 0.0f, 1.5f);
        doClap (strength * 0.9f, ctx);
    }

    void render (float* l, float* r, int n, const GenContext& ctx) noexcept override
    {
        const float* p = ctx.phys;
        const float wingSize = p[0], flapRate = p[1], flex = p[2], featherDensity = p[3], airRes = p[4];
        const float flightSpeed = p[5], flightIntensity = p[6], asym = p[7], aero = p[8], bodyRes = p[9];
        const float inten = ctx.intensity();
        const float fs = ctx.freqScale() * std::sqrt (ctx.noteRatio);
        const int stage = ctx.beh ? ctx.beh->stage : -1;
        const bool takeoffOrLanding = (stage == 0 || stage == 5);
        if (ctx.beh && ctx.beh->stageChanged && takeoffOrLanding) doClap (0.8f * flightIntensity, ctx);

        // Rates & spectra
        const float rate = flapRate * ctx.speed() * (1.3f - 0.6f * wingSize) * std::pow (ctx.noteRatio, 0.25f) * (1.0f + 0.1f * ctx.micro);
        const float down = 0.55f + 0.1f * airRes;                           // downstroke fraction
        const float sharp = 1.2f + 3.0f * (1.0f - flex);                     // pulse exponent
        const float strokeHz = (250.0f + std::pow (1.0f - wingSize, 2.0f) * 3200.0f) * fs;
        const float strokeQ = 0.6f + ctx.resonance * 2.5f;
        const float envCut = 25.0f + 220.0f * (1.0f - flex);
        const float amp = (0.25f + 0.9f * flightIntensity) * (0.35f + 0.9f * inten) * (0.6f + 0.6f * airRes) * (1.0f + forcedBoost * 0.5f) * ctx.velocity;
        forcedBoost *= std::pow (0.2f, (float) n / sr);

        // Body resonance modes (cavity + sternum). Re-configured per block (cheap: 3 coefficient sets).
        {
            const float base = (110.0f + (1.0f - wingSize) * 420.0f) * fs;
            const float ratios[3] { 1.0f, 1.93f, 3.12f };
            const float decays[3] { 0.06f, 0.04f, 0.025f };
            const float gains[3]  { 1.0f, 0.5f, 0.25f };
            body.configure (base, ratios, decays, gains, 3, 1.0f + ctx.resonance * 3.0f, 0.3f);
        }
        for (int w = 0; w < 2; ++w)
        {
            const float detune = w == 0 ? 1.0f : 1.0f + asym * 0.15f;
            wing[w].stroke.setQ (std::min (strokeHz * detune, sr * 0.4f), strokeQ);
            wing[w].feather.set (std::min (sr * 0.45f, (3200.0f + featherDensity * 3500.0f) * std::sqrt (fs)), 0.15f);
            wing[w].envSmooth.setCutoff (envCut);
        }
        aeroFilter.set (std::min (sr * 0.45f, 300.0f + flightSpeed * 3800.0f * std::sqrt (fs)), 0.1f);
        clapFilter.setQ (std::min (sr * 0.45f, 2200.0f * fs), 1.2f);

        updateGlide (n, inten, rate);
        const float aeroAmp = aero * flightSpeed * flightSpeed * (0.3f + inten) * 0.5f * ctx.velocity;
        const float crackleRate = featherDensity * 450.0f;
        const float asymAmp = 1.0f - asym * 0.45f;
        const float asymPhase = asym * 0.09f;

        for (int i = 0; i < n; ++i)
        {
            const float prev = phase;
            phase += rate / sr;
            if (phase >= 1.0f)
            {
                phase -= 1.0f;
                // top of the upstroke: possible wing clap
                const float clapProb = clamp (inten * flightIntensity * 1.1f - 0.45f, 0.0f, 0.8f) + (takeoffOrLanding ? 0.5f : 0.0f);
                if (glideGate > 0.5f && rng.chance (clapProb)) doClap (0.5f + 0.5f * inten, ctx);
            }
            (void) prev;
            const float gate = glideGateSmooth += (glideGate - glideGateSmooth) * 0.0008f;

            float outL = 0.0f, outR = 0.0f;
            for (int w = 0; w < 2; ++w)
            {
                float ph = phase + (w == 1 ? asymPhase : 0.0f); if (ph >= 1.0f) ph -= 1.0f;
                float eDown = 0.0f, eUp = 0.0f;
                if (ph < down) { const float s = std::sin (kPi * ph / down); eDown = std::pow (s, sharp); }
                else { const float s = std::sin (kPi * (ph - down) / (1.0f - down)); eUp = s * s; }
                // trailing edge flutter of flexible feathers during the upstroke
                const float flutter = 1.0f + flex * 0.6f * std::sin (kTwoPi * ph * 4.3f);
                float env = wing[w].envSmooth.lowpass (eDown + 0.18f * eUp * flutter) * gate;
                const float wAmp = (w == 0 ? 1.0f : asymAmp) * amp;

                const float nz = wing[w].noise.pink() * 4.0f;
                float s = wing[w].stroke.processBandNorm (nz) * env * wAmp * 2.2f;
                const float fric = wing[w].feather.process (wing[w].noise.white()) * (eUp * 0.8f + eDown * 0.25f) * featherDensity * wAmp * 0.35f * gate;
                s += fric;

                // body thump from the rising edge of the power stroke
                const float dEnv = std::max (0.0f, env - wing[w].prevEnv) * 40.0f;
                wing[w].prevEnv = env;
                bodyIn += dEnv * bodyRes * wAmp;

                if (rng.uniform() < crackleRate * (eUp + 0.4f * eDown) * gate / sr)
                    crackle.spawn (rng.range (3000.0f, 9000.0f), 0.0f, rng.range (0.02f, 0.08f) * wAmp * featherDensity,
                                   rng.range (0.002f, 0.006f), w == 0 ? -0.5f : 0.5f);
                if (w == 0) outL += s * 0.85f, outR += s * 0.35f; else outL += s * 0.35f, outR += s * 0.85f;
            }
            const float b = body.process (bodyIn) * 0.6f; bodyIn = 0.0f;
            const float turb = 1.0f + 0.5f * turbulence.advance (1);
            const float a = aeroFilter.process (aeroNoise.pink()) * aeroAmp * turb * 2.5f;
            float cl = 0.0f;
            if (clap.active()) { const float c = clap.process(); cl = clapFilter.processBandNorm (c + clapNoise.white() * std::abs (c)) * 2.5f; bodyIn += c * 0.4f * bodyRes; }
            float cL = 0.0f, cR = 0.0f; crackle.process (cL, cR);
            l[i] = outL + b + a + cl + cL;
            r[i] = outR + b + a * 0.9f + cl + cR;
        }
    }

private:
    void doClap (float strength, const GenContext& ctx) noexcept
    {
        (void) ctx;
        clap.trigger (clamp (strength, 0.0f, 1.2f) * 0.6f, 2.5f, 0.6f);
    }

    void updateGlide (int n, float inten, float rate) noexcept
    {
        // Flap-gliding below ~0.45 intensity: bursts of 3–7 flaps, glides of 0.3–1.6 s.
        if (inten > 0.45f) { glideGate = 1.0f; flapping = true; return; }
        glideTimer -= (float) n / sr;
        if (glideTimer <= 0.0f)
        {
            flapping = ! flapping;
            glideGate = flapping ? 1.0f : 0.0f;
            glideTimer = flapping ? rng.range (3.0f, 7.0f) / std::max (0.5f, rate) : rng.range (0.3f, 1.6f) * (0.5f + (0.45f - inten) * 2.0f);
        }
    }

    struct Wing
    {
        dsp::ColouredNoise noise;
        dsp::SVF stroke, feather;
        dsp::OnePole envSmooth;
        float prevEnv = 0.0f;
    } wing[2];

    float sr = 48000.0f, phase = 0.0f, forcedBoost = 0.0f, bodyIn = 0.0f;
    float glideGate = 1.0f, glideGateSmooth = 1.0f, glideTimer = 0.0f; bool flapping = true; int lastStage = -1;
    Rng rng;
    dsp::ColouredNoise aeroNoise, clapNoise;
    dsp::SVF aeroFilter, clapFilter;
    RandomWalk turbulence;
    dsp::ModalBank<3> body;
    dsp::ChirpPool<24> crackle;
    dsp::ImpactExciter clap;
};
} // namespace natura
