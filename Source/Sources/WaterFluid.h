// NATURA — SOURCE 05: WATER & FLUID DYNAMICS
//
// Based on the acoustic bubble model (Minnaert resonance, van den Doel 2005 "Physically based models for liquid sounds"):
//   f0 = 3.26 / r  [Hz, r in metres]   damping d = 0.043 f + 0.0014 f^1.5   rising pitch f(t) = f0 (1 + ξ d t)
//  * Drops: Poisson-distributed droplet impacts → short impact click + a bubble whose radius follows Drop Size.
//  * Flow: dense populations of tiny bubbles plus band-limited, slowly moving flow noise (streams, rivers).
//  * Bubbling: larger, slower bubbles (gurgling, boiling, underwater exhalation).
//  * Splash: burst of many bubbles and spray noise (events, note-ons, SURGE stage).
//  * Turbulence: widens radius distribution, increases chirp and flow noise motion.
//  * Viscosity: faster damping and lower chirp (thick fluids).
//  * Underwater: low-pass, larger bubbles and low pressure rumble.
#pragma once
#include "SourceGenerator.h"
#include "../DSP/NoiseColours.h"
#include "../DSP/Oscillators.h"

namespace natura
{
class WaterFluid final : public SourceGenerator
{
public:
    void prepare (double sampleRate, uint32_t seed) override
    {
        sr = (float) sampleRate; rng.setSeed (seed);
        bubbles.prepare (sampleRate);
        noise.prepare (sampleRate, seed ^ 0x81u);
        flowBp.prepare (sampleRate); flowBp.setMode (dsp::SVF::Mode::BandPass);
        sprayHp.prepare (sampleRate); sprayHp.setMode (dsp::SVF::Mode::HighPass);
        clickHp.prepare (sampleRate); clickHp.setMode (dsp::SVF::Mode::HighPass);
        rumble.prepare (sampleRate); rumble.setMode (dsp::SVF::Mode::LowPass);
        uwL.prepare (sampleRate); uwR.prepare (sampleRate); uwL.setMode (dsp::SVF::Mode::LowPass); uwR.setMode (dsp::SVF::Mode::LowPass);
        flowWalk.prepare (sampleRate); flowWalk.seed (seed ^ 0x82u); flowWalk.setRate (0.8f);
        click.prepare (sampleRate, seed ^ 0x83u);
    }
    void start (const GenContext& ctx) override
    {
        dropTimer = 0.0f; flowTimer = 0.0f; bubbleTimer = 0.0f;
        if (ctx.phys[5] > 0.05f) splash (ctx.phys[5] * ctx.velocity, ctx);
        else drop (ctx, 1.0f);
    }
    void triggerEvent (float strength, const GenContext& ctx) override
    {
        if (ctx.phys[5] > 0.2f) splash (strength * ctx.phys[5], ctx); else drop (ctx, strength);
    }

    void render (float* l, float* r, int n, const GenContext& ctx) noexcept override
    {
        const float* p = ctx.phys;
        const float dropRate = p[0], flow = p[2], bubbling = p[3], turb = p[4], viscosity = p[6], under = p[7];
        const float inten = ctx.intensity();
        if (ctx.beh && ctx.beh->stageChanged && ctx.beh->stage == 3) splash (0.8f * (0.3f + p[5]), ctx);   // SURGE

        const float fs = ctx.freqScale() * std::sqrt (ctx.noteRatio);
        const float flowCentre = (500.0f + 1500.0f * (0.5f + 0.5f * flowWalk.advance (n) * (0.3f + turb))) * fs;
        flowBp.set (std::min (sr * 0.45f, flowCentre), 0.25f + 0.3f * ctx.resonance);
        sprayHp.set (1500.0f, 0.1f);
        clickHp.set (2500.0f, 0.1f);
        rumble.set (90.0f, 0.2f);
        const float uwCut = std::min (sr * 0.45f, 20000.0f * std::pow (0.035f, under));
        uwL.set (uwCut, 0.15f); uwR.set (uwCut, 0.15f);

        const float dropLambda = dropRate * (0.3f + inten * 1.2f) * (1.0f + 0.3f * ctx.micro);
        const float flowLambda = flow * 700.0f * (0.3f + inten);
        const float bubbleLambda = bubbling * 30.0f * (0.3f + inten);

        for (int i = 0; i < n; ++i)
        {
            dropTimer -= 1.0f / sr; flowTimer -= 1.0f / sr; bubbleTimer -= 1.0f / sr;
            if (dropTimer <= 0.0f) { if (dropLambda > 0.001f) drop (ctx, 1.0f); dropTimer = rng.poissonInterval (std::max (0.001f, dropLambda)); }
            if (flowTimer <= 0.0f)
            {
                if (flowLambda > 0.01f)
                    spawnBubble (rng.range (0.25f, 1.6f) * (1.0f + turb * rng.uniform()), 0.05f * flow, viscosity, turb, under, ctx);
                flowTimer = rng.poissonInterval (std::max (0.01f, flowLambda));
            }
            if (bubbleTimer <= 0.0f)
            {
                if (bubbleLambda > 0.01f)
                    spawnBubble (rng.range (2.0f, 11.0f), 0.22f * bubbling, viscosity, turb + 0.3f, under, ctx);
                bubbleTimer = rng.poissonInterval (std::max (0.01f, bubbleLambda));
            }

            float sl = 0.0f, srr = 0.0f;
            bubbles.process (sl, srr);
            const float w = noise.next (dsp::ColouredNoise::White);
            const float fl = flowBp.processBandNorm (noise.pink() * 3.0f) * flow * (0.12f + 0.25f * turb) * (0.4f + inten);
            sl += fl; srr += fl * 0.85f;
            if (sprayEnv > 1.0e-5f) { const float sp = sprayHp.process (w) * sprayEnv; sl += sp; srr += sp * 0.9f; sprayEnv *= sprayDecay; }
            if (click.active()) { const float c = clickHp.process (click.process()) * p[8]; sl += c * clickPanL; srr += c * clickPanR; }
            if (under > 0.0f)
            {
                const float rb = rumble.process (noise.next (dsp::ColouredNoise::Brown)) * under * 0.5f * (0.3f + inten);
                sl = uwL.process (sl) + rb; srr = uwR.process (srr) + rb;
            }
            l[i] = sl * ctx.velocity; r[i] = srr * ctx.velocity;
        }
    }

private:
    void spawnBubble (float radiusMm, float amp, float viscosity, float turb, float under, const GenContext& ctx) noexcept
    {
        const float fs = ctx.freqScale() * std::sqrt (ctx.noteRatio);
        const float rmm = std::max (0.12f, radiusMm * (1.0f + under) / fs);
        const float f = clamp (3260.0f / rmm, 60.0f, sr * 0.44f);
        const float d = 0.043f * f + 0.0014f * std::pow (f, 1.5f);
        const float t60 = 6.9078f / d * (1.0f - 0.6f * viscosity) * (1.0f + ctx.resonance);
        const float xi = 0.1f + 0.2f * turb - 0.07f * viscosity;
        const float rise = f * xi * d;
        const float a = amp * std::sqrt (rmm / 3.0f) * rng.range (0.4f, 1.0f);
        bubbles.spawn (f, rise, a, t60, rng.bipolar() * ctx.phys[9]);
    }
    void drop (const GenContext& ctx, float strength) noexcept
    {
        const float size = ctx.phys[1];
        const float rmm = (0.6f + 5.5f * size) * std::exp (0.35f * rng.gaussian());
        spawnBubble (rmm, 0.35f * clamp (strength, 0.0f, 1.5f), ctx.phys[6], ctx.phys[4], ctx.phys[7], ctx);
        click.trigger (0.4f * strength * (0.5f + size), 0.6f + 0.8f * size, 0.9f);
        const float pan = rng.bipolar() * ctx.phys[9];
        panGains (pan, clickPanL, clickPanR);
    }
    void splash (float strength, const GenContext& ctx) noexcept
    {
        const int count = 12 + (int) (40.0f * clamp (strength, 0.0f, 1.0f));
        for (int k = 0; k < count; ++k)
            spawnBubble (std::exp (rng.range (std::log (0.4f), std::log (8.0f))), 0.12f * strength, ctx.phys[6], ctx.phys[4] + 0.3f, ctx.phys[7], ctx);
        sprayEnv = 0.25f * strength; sprayDecay = std::exp (-6.9f / ((0.12f + 0.25f * strength) * sr));
        click.trigger (0.8f * strength, 3.0f, 0.95f);
        clickPanL = clickPanR = 0.707f;
    }

    float sr = 48000.0f, dropTimer = 0, flowTimer = 0, bubbleTimer = 0, sprayEnv = 0, sprayDecay = 0.99f;
    float clickPanL = 0.707f, clickPanR = 0.707f;
    Rng rng;
    dsp::ChirpPool<96> bubbles;
    dsp::ColouredNoise noise;
    dsp::SVF flowBp, sprayHp, clickHp, rumble, uwL, uwR;
    RandomWalk flowWalk;
    dsp::ImpactExciter click;
};
} // namespace natura
