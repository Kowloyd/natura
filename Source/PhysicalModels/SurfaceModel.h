// NATURA — surface / contact model used by Animal Movement and Human Foley.
// An impact force pulse (Hertz-like contact) excites a small modal body of the surface; granular
// surfaces (gravel, snow, leaves) add stochastic micro-collisions; soft surfaces add damped noise,
// mud adds low "squelch" bubble chirps; friction adds a post-impact scrape.
#pragma once
#include "../DSP/Oscillators.h"
#include "../DSP/NoiseColours.h"

namespace natura::phys
{
enum SurfaceMaterial { Dirt = 0, Grass, Gravel, Snow, Mud, Wood, Stone, Leaves, Concrete, Carpet, Tile, Metal, NumSurfaces };

struct SurfaceDef
{
    float modalBase;            // Hz
    float ratios[4], decays[4], gains[4];
    float modalAmt;             // modal body contribution
    float noiseCut, noiseDecayMs, noiseAmt;  // contact noise
    float grains;               // micro-collisions per impact
    float grainLo, grainHi, grainT60ms;
    float squelch;              // mud
    float contactScale;         // contact duration multiplier (soft surfaces = longer)
};

inline const SurfaceDef& surfaceDef (int m) noexcept
{
    static const SurfaceDef defs[NumSurfaces] = {
        // base   ratios                    decays                         gains                   mAmt noiseCut dMs  nAmt grains lo    hi     t60  sq   contact
        { 90,  {1,2.3f,3.9f,5.1f}, {.05f,.03f,.02f,.015f}, {1,.5f,.3f,.2f}, .6f, 900, 40, .7f, 6, 600, 2500, 6, 0, 1.4f },     // Dirt
        { 120, {1,2.1f,3.3f,4.7f}, {.03f,.02f,.01f,.01f},  {1,.4f,.2f,.1f}, .2f, 4500, 70, .8f, 25, 3000, 9000, 2, 0, 1.6f },   // Grass
        { 150, {1,2.4f,3.7f,5.5f}, {.04f,.03f,.02f,.01f},  {1,.6f,.4f,.3f}, .3f, 2500, 45, .4f, 40, 1800, 9000, 9, 0, 1.0f },   // Gravel
        { 110, {1,2.0f,3.0f,4.0f}, {.03f,.02f,.01f,.01f},  {1,.3f,.2f,.1f}, .2f, 1800, 90, .6f, 35, 900, 4000, 5, 0, 2.0f },    // Snow
        { 70,  {1,1.8f,2.9f,4.0f}, {.06f,.04f,.03f,.02f},  {1,.4f,.2f,.1f}, .5f, 500, 120, .5f, 4, 300, 900, 10, 1, 2.2f },    // Mud
        { 180, {1,2.57f,4.2f,6.1f},{.18f,.09f,.05f,.03f},  {1,.6f,.4f,.25f}, 1.0f, 3000, 15, .3f, 2, 1500, 4000, 15, 0, 0.8f },// Wood
        { 700, {1,2.31f,3.9f,5.7f},{.05f,.03f,.02f,.012f}, {1,.7f,.5f,.3f}, .7f, 5000, 10, .5f, 3, 3000, 8000, 12, 0, 0.6f },  // Stone
        { 200, {1,2.2f,3.5f,4.8f}, {.02f,.015f,.01f,.01f}, {1,.3f,.2f,.1f}, .1f, 5000, 60, .4f, 60, 2000, 10000, 3, 0, 1.3f }, // Leaves
        { 900, {1,2.4f,4.1f,6.3f}, {.04f,.025f,.015f,.01f},{1,.7f,.5f,.3f}, .8f, 6000, 8, .5f, 1, 3000, 7000, 6, 0, 0.6f },    // Concrete
        { 100, {1,2.0f,3.1f,4.2f}, {.02f,.015f,.01f,.01f}, {1,.3f,.1f,.05f}, .3f, 900, 25, .6f, 0, 1000, 2000, 2, 0, 2.0f },   // Carpet
        { 1200,{1,2.7f,4.6f,7.0f}, {.08f,.05f,.03f,.02f},  {1,.8f,.6f,.4f}, .9f, 7000, 6, .4f, 1, 4000, 9000, 8, 0, 0.5f },    // Tile
        { 450, {1,2.76f,5.4f,8.93f},{.6f,.4f,.25f,.15f},   {1,.8f,.6f,.5f}, 1.0f, 6000, 10, .3f, 0, 3000, 8000, 20, 0, 0.5f }, // Metal
    };
    return defs[clamp (m, 0, NumSurfaces - 1)];
}

class SurfaceModel
{
public:
    void prepare (double sampleRate, uint32_t seed)
    {
        sr = (float) sampleRate; rng.setSeed (seed);
        exciter.prepare (sampleRate, seed ^ 0x1234u);
        body.prepare (sampleRate); grains.prepare (sampleRate);
        noise.prepare (sampleRate, seed ^ 0x77u);
        contactFilter.prepare (sampleRate); contactFilter.setMode (dsp::SVF::Mode::LowPass);
        scrapeFilter.prepare (sampleRate); scrapeFilter.setMode (dsp::SVF::Mode::BandPass);
        squelchPool.prepare (sampleRate);
    }
    void setMaterial (int m, float sizeScale) noexcept
    {
        material = m; const auto& d = surfaceDef (m);
        body.configure (d.modalBase * sizeScale, d.ratios, d.decays, d.gains, 4, 1.0f, 0.2f);
        scale = sizeScale;
    }
    /** force 0..~1.5, contactMs base contact duration, brightness 0..1, friction 0..1 (scrape), pan -1..1 */
    void trigger (float force, float contactMs, float brightness, float friction, float pan) noexcept
    {
        const auto& d = surfaceDef (material);
        exciter.trigger (force, contactMs * d.contactScale, 0.15f + 0.3f * (1.0f - brightness));
        noiseEnv = force * d.noiseAmt;
        noiseDecay = std::exp (-6.9f / (d.noiseDecayMs * 0.001f * sr * (0.6f + 0.8f * (1.0f - brightness))));
        contactFilter.set (std::min (sr * 0.45f, d.noiseCut * scale * (0.4f + 1.2f * brightness)), 0.1f);
        grainsLeft = (int) std::round (d.grains * (0.4f + force) * (0.6f + 0.8f * rng.uniform()));
        grainTimer = 0.0f; grainWindow = (0.005f + 0.03f * rng.uniform()) * sr;
        grainForce = force; lastPan = pan;
        scrapeEnv = friction * force * 0.6f;
        scrapeDecay = std::exp (-6.9f / ((0.02f + 0.12f * friction) * sr));
        scrapeFilter.set (std::min (sr * 0.45f, (1200.0f + 2500.0f * brightness) * scale), 0.25f);
        if (d.squelch > 0.0f)
            for (int i = 0; i < 3; ++i)
                squelchPool.spawn (rng.range (120, 420) * scale, rng.range (300, 1200), 0.25f * force * d.squelch, rng.range (0.03f, 0.08f), pan + rng.bipolar() * 0.2f);
    }

    void render (float* l, float* r, int n) noexcept
    {
        const auto& d = surfaceDef (material);
        float gl, gr; panGains (lastPan * 0.6f, gl, gr);
        for (int i = 0; i < n; ++i)
        {
            const float f = exciter.process();
            float mono = body.process (f) * d.modalAmt;
            // contact noise burst
            if (noiseEnv > 1.0e-5f) { mono += contactFilter.process (noise.next (dsp::ColouredNoise::White)) * noiseEnv; noiseEnv *= noiseDecay; }
            mono += f * 0.35f;   // direct low "thud" of the contact force
            if (scrapeEnv > 1.0e-5f) { mono += scrapeFilter.processBandNorm (noise.next (dsp::ColouredNoise::Pink)) * scrapeEnv * 2.0f; scrapeEnv *= scrapeDecay; }
            float sl = mono * gl, srr = mono * gr;
            // granular micro-collisions spread over a short window after contact
            if (grainsLeft > 0)
            {
                grainTimer -= 1.0f;
                if (grainTimer <= 0.0f)
                {
                    const float fq = std::exp (rng.range (std::log (d.grainLo), std::log (d.grainHi))) * scale;
                    grains.spawn (fq, 0.0f, grainForce * rng.range (0.05f, 0.35f), d.grainT60ms * 0.001f * rng.range (0.5f, 1.5f),
                                  clamp (lastPan + rng.bipolar() * 0.5f, -1.0f, 1.0f));
                    --grainsLeft;
                    grainTimer = grainWindow / std::max (1, grainsLeft + 1) * rng.range (0.3f, 1.7f);
                }
            }
            grains.process (sl, srr);
            squelchPool.process (sl, srr);
            l[i] += sl; r[i] += srr;
        }
    }

private:
    float sr = 48000.0f, scale = 1.0f, lastPan = 0.0f;
    int material = 0;
    Rng rng;
    dsp::ImpactExciter exciter;
    dsp::ModalBank<4> body;
    dsp::ChirpPool<48> grains;
    dsp::ChirpPool<8> squelchPool;
    dsp::ColouredNoise noise;
    dsp::SVF contactFilter, scrapeFilter;
    float noiseEnv = 0, noiseDecay = 0.99f, scrapeEnv = 0, scrapeDecay = 0.99f;
    int grainsLeft = 0; float grainTimer = 0, grainWindow = 100, grainForce = 0;
};
} // namespace natura::phys
