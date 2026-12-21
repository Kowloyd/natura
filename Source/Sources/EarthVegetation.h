// NATURA — SOURCE 07: EARTH & VEGETATION
//
// Stochastic contact-granular model (Cook's PhISEM family generalised):
//  * Activity drives a Poisson stream of micro-collisions ("grains"). Each grain is a decaying resonance whose
//    frequency/decay distribution is material specific (leaves crackle, gravel crunch, ice ring, soil crumble).
//  * Crunch = avalanche clustering: a grain may trigger a burst of follow-up grains (fracturing aggregates).
//  * Drag: continuous friction noise of objects sliding / brushing (grass swish, leaf rustle, soil scrape).
//  * Material body: modal bank (wood, stone, ice) excited by grains in proportion to Hardness.
//  * Break events (Break Rate, note-on, events): sharp fracture transient followed by a decelerating
//    splinter sequence (branches snapping, ice cracking with downward chirps, stones knocking).
//  * Moisture: damping + darker spectrum.  Size: frequency scale.  Spread: stereo scatter of grains.
#pragma once
#include "SourceGenerator.h"
#include "../DSP/NoiseColours.h"
#include "../DSP/Oscillators.h"

namespace natura
{
class EarthVegetation final : public SourceGenerator
{
public:
    void prepare (double sampleRate, uint32_t seed) override
    {
        sr = (float) sampleRate; rng.setSeed (seed);
        grains.prepare (sampleRate);
        noise.prepare (sampleRate, seed ^ 0xA1u);
        dragF.prepare (sampleRate); dragF.setMode (dsp::SVF::Mode::BandPass);
        toneL.prepare (sampleRate); toneR.prepare (sampleRate);
        dragWalk.prepare (sampleRate); dragWalk.seed (seed ^ 0xA2u); dragWalk.setRate (1.7f);
        bodyBank.prepare (sampleRate);
        snap.prepare (sampleRate, seed ^ 0xA3u);
        snapF.prepare (sampleRate); snapF.setMode (dsp::SVF::Mode::HighPass);
    }
    void start (const GenContext& ctx) override
    {
        grainTimer = 0.0f; breakTimer = rng.poissonInterval (0.5f);
        if (ctx.phys[2] > 0.3f) fracture (ctx.phys[2] * ctx.velocity, ctx);
    }
    void triggerEvent (float strength, const GenContext& ctx) override { fracture (strength, ctx); }

    void render (float* l, float* r, int n, const GenContext& ctx) noexcept override
    {
        const float* p = ctx.phys;
        const int mat = clamp ((int) std::lround (p[0]), 0, 7);
        const float activity = p[1], force = p[2], hardness = p[3], size = p[4], moisture = p[5];
        const float crunch = p[6], breakRate = p[7], dragAmt = p[8];
        const auto& m = material (mat);
        const float inten = ctx.intensity();
        const float scale = std::exp2 (1.0f - 2.0f * size) * ctx.freqScale() * std::sqrt (ctx.noteRatio);
        if (ctx.beh && ctx.beh->stageChanged && ctx.beh->stage == 0) fracture (0.6f + 0.4f * force, ctx);   // DISTURB

        bodyBank.configure (m.modalBase * scale, m.ratios, m.decays, m.gains, 4,
                            (1.0f - 0.7f * moisture) * (0.6f + hardness) * (1.0f + ctx.resonance * 2.0f), 0.3f + 0.6f * moisture);
        dragF.set (std::min (sr * 0.45f, m.dragHz * scale * (1.0f - 0.5f * moisture)), 0.1f + 0.3f * ctx.resonance);
        const float toneCut = std::min (sr * 0.45f, (2500.0f + 16000.0f * hardness) * (1.0f - 0.6f * moisture));
        toneL.setCutoff (toneCut); toneR.setCutoff (toneCut);
        snapF.set (1200.0f, 0.1f);

        const float lambda = activity * activity * m.grainRate * (0.2f + inten * 1.3f) * (1.0f + 0.2f * ctx.micro);
        const float dragGain = (dragAmt * 0.8f + m.dragAmt * activity) * std::sqrt (activity) * (0.2f + inten) * 0.35f;
        const float breakLambda = breakRate * breakRate * 3.0f * (0.2f + activity);

        for (int i = 0; i < n; ++i)
        {
            grainTimer -= 1.0f / sr;
            if (grainTimer <= 0.0f)
            {
                if (lambda > 0.01f) grain (m, force, hardness, moisture, scale, ctx, 1.0f);
                grainTimer = rng.poissonInterval (std::max (0.01f, lambda));
                if (rng.chance (crunch * 0.35f)) avalanche = 2 + rng.integer (6);
            }
            if (avalanche > 0 && rng.uniform() < 600.0f / sr) { grain (m, force, hardness, moisture, scale, ctx, 0.7f); --avalanche; }
            breakTimer -= 1.0f / sr;
            if (breakTimer <= 0.0f) { if (breakLambda > 0.005f) fracture (0.4f + 0.5f * force, ctx); breakTimer = rng.poissonInterval (std::max (0.005f, breakLambda)); }
            if (splinters > 0)
            {
                splinterTimer -= 1.0f;
                if (splinterTimer <= 0.0f)
                {
                    grain (m, force * 1.2f, hardness, moisture, scale * rng.range (0.8f, 1.6f), ctx, 1.3f);
                    --splinters; splinterInterval *= 1.18f; splinterTimer = splinterInterval * rng.range (0.6f, 1.4f);
                }
            }

            float sl = 0.0f, srr = 0.0f;
            grains.process (sl, srr);
            const float b = bodyBank.process (bodyIn) * m.modalAmt * (0.3f + hardness); bodyIn = 0.0f;
            sl += b; srr += b;
            const float d = dragF.processBandNorm (noise.next (dsp::ColouredNoise::Pink) * 3.0f) * dragGain * (0.55f + 0.45f * dragWalk.advance (1));
            sl += d; srr += d * 0.9f;
            if (snap.active()) { const float s = snapF.process (snap.process()); sl += s; srr += s; bodyIn += s * 0.35f; }
            l[i] = toneL.lowpass (sl) * ctx.velocity; r[i] = toneR.lowpass (srr) * ctx.velocity;
        }
    }

private:
    struct Material
    {
        float grainRate, lo, hi, t60ms;   // grains/s at activity 1, frequency range, decay
        float dragHz, dragAmt;
        float modalBase, ratios[4], decays[4], gains[4], modalAmt;
        float chirp;                      // relative chirp per second (ice cracks: negative)
        int   splinters;
    };
    static const Material& material (int m) noexcept
    {
        static const Material mats[8] = {
            { 420, 1500, 9500, 4,   4200, 0.55f, 300,  {1,2.2f,3.4f,4.9f}, {.02f,.015f,.01f,.008f}, {1,.4f,.2f,.1f}, 0.05f, 0, 6 },   // Leaves
            { 60,  700,  4000, 18,  1600, 0.20f, 320,  {1,2.57f,4.2f,6.1f},{.09f,.05f,.03f,.02f},   {1,.6f,.4f,.2f}, 0.8f, 0, 14 },  // Branches
            { 160, 3000, 9500, 2,   5200, 0.90f, 400,  {1,2.0f,3.0f,4.0f}, {.01f,.01f,.01f,.01f},   {1,.3f,.2f,.1f}, 0.02f, 0, 3 },  // Grass
            { 30,  400,  2200, 35,  1100, 0.15f, 180,  {1,2.57f,4.2f,6.1f},{.18f,.1f,.06f,.04f},    {1,.6f,.4f,.25f}, 1.0f, 0, 8 },  // Wood
            { 25,  1500, 6500, 25,  2200, 0.10f, 1100, {1,2.31f,3.9f,5.7f},{.06f,.04f,.025f,.015f}, {1,.7f,.5f,.3f}, 0.7f, 0, 4 },   // Stones
            { 650, 2000, 9500, 8,   3000, 0.30f, 900,  {1,2.4f,3.7f,5.5f}, {.03f,.02f,.015f,.01f},  {1,.6f,.4f,.3f}, 0.25f, 0, 10 }, // Gravel
            { 160, 250,  1500, 7,   700,  0.60f, 120,  {1,1.9f,2.8f,3.7f}, {.04f,.03f,.02f,.01f},   {1,.4f,.2f,.1f}, 0.4f, 0, 5 },   // Soil
            { 40,  2500, 12000, 80, 6000, 0.10f, 2400, {1,2.76f,5.4f,8.93f},{.4f,.28f,.18f,.1f},    {1,.7f,.5f,.4f}, 0.9f, -2.5f, 12 } // Ice
        };
        return mats[clamp (m, 0, 7)];
    }

    void grain (const Material& m, float force, float hardness, float moisture, float scale, const GenContext& ctx, float boost) noexcept
    {
        const float f = std::exp (rng.range (std::log (m.lo), std::log (m.hi))) * scale;
        const float t60 = m.t60ms * 0.001f * (1.0f - 0.7f * moisture) * (0.5f + hardness) * rng.range (0.6f, 1.4f) * (1.0f + ctx.resonance);
        const float u = rng.uniform();
        const float amp = (0.04f + 0.25f * force) * u * u * boost;
        grains.spawn (f, f * m.chirp, amp, t60, clamp (rng.bipolar() * ctx.phys[9], -1.0f, 1.0f));
        bodyIn += amp * hardness * 0.3f;
    }

    void fracture (float strength, const GenContext& ctx) noexcept
    {
        const auto& m = material (clamp ((int) std::lround (ctx.phys[0]), 0, 7));
        snap.trigger (clamp (strength, 0.0f, 1.5f) * 0.45f, 0.8f + 1.5f * (1.0f - ctx.phys[3]), 0.85f);
        splinters = (int) (m.splinters * (0.5f + 0.5f * strength));
        splinterInterval = (0.002f + 0.004f * rng.uniform()) * sr;
        splinterTimer = splinterInterval;
    }

    float sr = 48000.0f, grainTimer = 0, breakTimer = 1, bodyIn = 0, splinterTimer = 0, splinterInterval = 100;
    int avalanche = 0, splinters = 0;
    Rng rng;
    dsp::ChirpPool<48> grains;
    dsp::ColouredNoise noise;
    dsp::SVF dragF, snapF;
    dsp::OnePole toneL, toneR;
    RandomWalk dragWalk;
    dsp::ModalBank<4> bodyBank;
    dsp::ImpactExciter snap;
};
} // namespace natura
