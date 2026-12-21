// NATURA — SOURCE 03: HUMAN FOLEY
//
//  * Biped footsteps: heel strike followed by toe/ball contact (110 ms walking → 45 ms running), forces and
//    contact time from body weight, shoe hardness (sneaker ↔ hard heel click) and surface material.
//  * Clothing: fabric friction noise modulated by limb swing + crinkle micro-events.
//  * Breathing: noise through inhale / exhale formant pairs, breathing rate and depth follow exertion.
//  * Body impacts: low chest / body thump with cloth burst (events, STOP stage, random fidgets).
#pragma once
#include "SourceGenerator.h"
#include "../PhysicalModels/SurfaceModel.h"

namespace natura
{
class HumanFoley final : public SourceGenerator
{
public:
    void prepare (double sampleRate, uint32_t seed) override
    {
        sr = (float) sampleRate; rng.setSeed (seed);
        surface.prepare (sampleRate, seed ^ 0x61u);
        noise.prepare (sampleRate, seed ^ 0x62u);
        for (auto* f : { &cloth, &breathF1, &breathF2, &heelClick }) { f->prepare (sampleRate); f->setMode (dsp::SVF::Mode::BandPass); }
        crinkle.prepare (sampleRate);
        thump.prepare (sampleRate);
        thumpEx.prepare (sampleRate, seed ^ 0x63u);
    }
    void start (const GenContext&) override { stepPhase = 0.98f; breathPhase = rng.uniform(); toeTimer = -1.0f; footSide = 0; }
    void triggerEvent (float strength, const GenContext& ctx) override { bodyImpact (strength, ctx); }

    void render (float* l, float* r, int n, const GenContext& ctx) noexcept override
    {
        const float* p = ctx.phys;
        const float pace = p[0], weight = p[1], shoe = p[2], steps = p[4], clothAmt = p[5], breathAmt = p[6];
        const float exertionBase = p[7], impacts = p[8], variation = p[9];
        static const int surfaceMap[8] { phys::Concrete, phys::Wood, phys::Gravel, phys::Grass, phys::Carpet, phys::Tile, phys::Snow, phys::Metal };
        const float fs = ctx.freqScale() * std::pow (ctx.noteRatio, 0.5f);
        surface.setMaterial (surfaceMap[clamp ((int) std::lround (p[3]), 0, 7)], fs * (1.15f - 0.3f * weight));

        const int stage = ctx.beh ? ctx.beh->stage : -1;
        const float exertion = clamp (exertionBase + (stage == 2 ? 0.5f : 0.0f) + (stage == 4 ? 0.3f : 0.0f), 0.0f, 1.0f);
        if (ctx.beh && ctx.beh->stageChanged && stage == 3) bodyImpact (0.8f, ctx);
        const bool walking = ! (stage == 0 || stage == 4);
        const float inten = ctx.intensity();
        const float stepRate = walking ? pace * ctx.speed() * (1.0f + exertion * 0.8f) * (1.0f + 0.04f * ctx.micro) : 0.0f;
        const float toeDelay = lerp (0.11f, 0.045f, exertion);

        cloth.set (std::min (sr * 0.45f, 2600.0f * std::sqrt (fs)), 0.2f + ctx.resonance * 0.3f);
        heelClick.setQ (std::min (sr * 0.45f, 3500.0f * fs), 2.0f);
        const float breathRate = (0.22f + exertion * 0.65f) * (0.8f + 0.4f * inten);
        const float thumpBase = (75.0f + (1.0f - weight) * 70.0f) * fs;
        { const float ratios[2] { 1.0f, 2.3f }; const float decays[2] { 0.15f, 0.07f }; const float gains[2] { 1.0f, 0.35f };
          thump.configure (thumpBase, ratios, decays, gains, 2, 1.0f + ctx.resonance, 0.2f); }

        breathState = -1;   // force formant update for this block (pitch may have changed)
        for (int i = 0; i < n; ++i)
        {
            stepPhase += stepRate / sr;
            if (stepPhase >= 1.0f)
            {
                stepPhase -= 1.0f;
                footSide ^= 1;
                const float var = 1.0f + variation * 0.35f * rng.bipolar();
                const float heelForce = (exertion > 0.6f ? 0.55f : 1.0f) * (0.4f + 0.6f * weight) * var * inten * 1.3f * steps * ctx.velocity;
                surface.trigger (heelForce, lerp (14.0f, 2.5f, shoe), shoe, 0.2f * (1.0f - shoe), footSide ? 0.25f : -0.25f);
                clickEnv = shoe * shoe * heelForce * 0.6f;
                toeTimer = toeDelay * (1.0f + variation * 0.2f * rng.bipolar()) * sr;
                toeForce = (exertion > 0.6f ? 1.0f : 0.55f) * (0.4f + 0.6f * weight) * var * inten * 1.3f * steps * ctx.velocity;
                for (int c = 0; c < (int) (clothAmt * 6.0f); ++c)
                    crinkle.spawn (rng.range (1800.0f, 6500.0f), 0.0f, clothAmt * rng.range (0.01f, 0.04f), rng.range (0.004f, 0.012f), rng.bipolar() * 0.4f);
            }
            if (toeTimer >= 0.0f && (toeTimer -= 1.0f) < 0.0f)
                surface.trigger (toeForce, lerp (10.0f, 3.0f, shoe), 0.4f + 0.5f * shoe, 0.25f, footSide ? 0.25f : -0.25f);
            if (impacts > 0.0f && rng.uniform() < impacts * 0.15f / sr) bodyImpact (0.3f + 0.4f * rng.uniform(), ctx);

            const float swing = std::sin (kPi * stepPhase);
            const float w = noise.next (dsp::ColouredNoise::White);
            float mono = cloth.processBandNorm (w) * clothAmt * (0.15f + swing * swing * (0.5f + exertion)) * 0.6f * ctx.velocity;

            // heel click (hard soles)
            if (clickEnv > 1.0e-5f) { mono += heelClick.processBandNorm (w) * clickEnv * 3.0f; clickEnv *= 0.992f; }

            // breathing: inhale 40 % / exhale 60 %, formants differ
            breathPhase += breathRate / sr; if (breathPhase >= 1.0f) breathPhase -= 1.0f;
            const bool inhale = breathPhase < 0.4f;
            const float bp = inhale ? breathPhase / 0.4f : (breathPhase - 0.4f) / 0.6f;
            const float benv = std::pow (std::sin (kPi * bp), inhale ? 2.0f : 1.4f) * (inhale ? 0.55f : 1.0f);
            if ((int) inhale != breathState)
            {
                breathState = (int) inhale;
                breathF1.setQ (std::min (sr * 0.45f, (inhale ? 1250.0f : 620.0f) * fs), inhale ? 4.0f : 2.0f);
                breathF2.setQ (std::min (sr * 0.45f, (inhale ? 2700.0f : 1650.0f) * fs), inhale ? 5.0f : 2.5f);
            }
            const float pn = noise.pink() * 3.0f;
            mono += (breathF1.processBandNorm (pn) + 0.6f * breathF2.processBandNorm (pn)) * benv * breathAmt * (0.25f + exertion * 0.9f) * 1.2f;

            if (thumpEx.active()) thumpIn += thumpEx.process();
            mono += thump.process (thumpIn) * 0.9f; thumpIn = 0.0f;

            float cl = 0, cr = 0; crinkle.process (cl, cr);
            l[i] = mono + cl; r[i] = mono + cr;
        }
        surface.render (l, r, n);
    }

private:
    void bodyImpact (float strength, const GenContext& ctx) noexcept
    {
        const float s = clamp (strength, 0.0f, 1.5f) * ctx.phys[8] * (0.5f + ctx.phys[1]) * ctx.velocity;
        thumpEx.trigger (s, 12.0f + 10.0f * ctx.phys[1], 0.2f);
        for (int c = 0; c < 10; ++c)
            crinkle.spawn (rng.range (1500.0f, 5000.0f), 0.0f, s * rng.range (0.02f, 0.06f), rng.range (0.005f, 0.02f), rng.bipolar() * 0.5f);
    }

    float sr = 48000.0f, stepPhase = 0.0f, breathPhase = 0.0f, toeTimer = -1.0f, toeForce = 0.0f, clickEnv = 0.0f, thumpIn = 0.0f;
    int footSide = 0, breathState = -1;
    Rng rng;
    phys::SurfaceModel surface;
    dsp::ColouredNoise noise;
    dsp::SVF cloth, breathF1, breathF2, heelClick;
    dsp::ChirpPool<24> crinkle;
    dsp::ModalBank<2> thump;
    dsp::ImpactExciter thumpEx;
};
} // namespace natura
