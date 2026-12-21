// NATURA — SOURCE 02: ANIMAL MOVEMENT
//
// Gait generator → footfall impacts → surface contact model.
//  * Movement Speed selects and blends gaits: crawl (<0.15), walk (4-beat lateral sequence),
//    trot/run (2-beat diagonal pairs), gallop (asymmetric 4-beat cluster + suspension phase).
//  * Each footfall: contact force ∝ Impact Force × Body Mass; contact time grows with foot size and mass.
//  * Body Mass also drives a low modal "body boom" (heavy animals) excited by each footfall.
//  * Friction adds a post-impact foot slide / scrape; crawling is a continuous friction drag.
//  * Body Movement: fur / skin / harness rustle modulated by the stride cycle.
//  * Jump Probability: occasional suspension followed by a heavy two-foot landing.
#pragma once
#include "SourceGenerator.h"
#include "../PhysicalModels/SurfaceModel.h"

namespace natura
{
class AnimalMovement final : public SourceGenerator
{
public:
    void prepare (double sampleRate, uint32_t seed) override
    {
        sr = (float) sampleRate; rng.setSeed (seed);
        surface.prepare (sampleRate, seed ^ 0x51u);
        bodyBoom.prepare (sampleRate);
        noise.prepare (sampleRate, seed ^ 0x52u);
        rustle.prepare (sampleRate); rustle.setMode (dsp::SVF::Mode::BandPass);
        drag.prepare (sampleRate); drag.setMode (dsp::SVF::Mode::BandPass);
        dragWalk.prepare (sampleRate); dragWalk.seed (seed ^ 0x53u); dragWalk.setRate (2.0f);
    }
    void start (const GenContext&) override
    {
        cyclePhase = rng.uniform(); nextFoot = 0; suspension = 0; bodyBoom.reset();
    }
    void triggerEvent (float strength, const GenContext& ctx) override { footfall (strength, ctx, rng.bipolar() * 0.3f); }

    void render (float* l, float* r, int n, const GenContext& ctx) noexcept override
    {
        const float* p = ctx.phys;
        const float mass = p[0], mspeed = p[1], stepFreq = p[2], frictionAmt = p[6], irregular = p[7];
        const float bodyMove = p[8], jumpProb = p[9];
        const int surf = (int) std::lround (p[5]);
        const float fs = ctx.freqScale() * std::pow (ctx.noteRatio, 0.5f);
        const float sizeScale = fs * (1.25f - 0.5f * mass);
        surface.setMaterial (surf, sizeScale);
        {
            const float base = (45.0f + (1.0f - mass) * 160.0f) * fs;
            const float ratios[2] { 1.0f, 2.4f }; const float decays[2] { 0.12f, 0.06f }; const float gains[2] { 1.0f, 0.3f };
            bodyBoom.configure (base, ratios, decays, gains, 2, 1.0f + ctx.resonance * 2.0f, 0.2f);
        }
        rustle.set (std::min (sr * 0.45f, 2200.0f * std::sqrt (fs)), 0.15f);
        drag.set (std::min (sr * 0.45f, 900.0f * fs), 0.2f + ctx.resonance * 0.3f);

        // gait selection
        const int stage = ctx.beh ? ctx.beh->stage : -1;
        const float effSpeed = clamp (mspeed + (stage == 2 ? 0.35f : 0.0f) + (stage == 4 || stage == 5 ? -0.15f : 0.0f), 0.0f, 1.0f);
        const int gait = effSpeed < 0.15f ? 0 : effSpeed < 0.45f ? 1 : effSpeed < 0.75f ? 2 : 3;
        static const float offsets[4][4] = { { 0.0f, 0.5f, 2.0f, 2.0f }, { 0.0f, 0.25f, 0.5f, 0.75f }, { 0.0f, 0.03f, 0.5f, 0.53f }, { 0.0f, 0.11f, 0.29f, 0.40f } };
        static const float forces[4][4]  = { { 0.25f, 0.25f, 0, 0 }, { 0.7f, 0.65f, 0.72f, 0.66f }, { 0.85f, 0.8f, 0.85f, 0.8f }, { 0.9f, 0.8f, 1.0f, 0.95f } };
        static const float gaitRate[4] = { 0.6f, 1.0f, 1.4f, 1.8f };
        const float rate = stepFreq * 0.5f * gaitRate[gait] * ctx.speed() * (1.0f + 0.05f * ctx.micro);
        if (ctx.beh && ctx.beh->stageChanged && stage == 3) pendingJump = true;

        const float inten = ctx.intensity();
        const float rustleAmp = bodyMove * (0.2f + inten) * 0.25f * ctx.velocity;
        const float dragAmp = (gait == 0 ? 0.5f : 0.08f) * (0.3f + frictionAmt) * (0.3f + inten) * ctx.velocity;

        int i = 0;
        while (i < n)
        {
            // advance to next footfall or end of block
            const int chunk = std::min (n - i, 16);
            for (int k = 0; k < chunk; ++k)
            {
                cyclePhase += rate / sr;
                if (cyclePhase >= 1.0f)
                {
                    cyclePhase -= 1.0f; nextFoot = 0;
                    if (suspension > 0) --suspension;
                    else if (pendingJump || rng.chance (jumpProb * 0.35f)) { pendingJump = false; suspension = 1; landingDue = true; }
                }
                if (nextFoot < 4 && offsets[gait][nextFoot] <= 1.0f)
                {
                    const float jitter = irregular * 0.04f * jitterFor (nextFoot);
                    if (cyclePhase >= offsets[gait][nextFoot] + jitter)
                    {
                        if (suspension == 0)
                        {
                            float f = forces[gait][nextFoot] * (1.0f + irregular * 0.4f * rng.bipolar());
                            if (landingDue && nextFoot < 2) { f *= 1.5f; }
                            if (nextFoot == 1) landingDue = false;
                            footfall (f * inten * 1.3f, ctx, (nextFoot % 2 == 0) ? -0.3f : 0.3f);
                        }
                        ++nextFoot;
                    }
                }
                const float swing = std::abs (std::sin (kTwoPi * cyclePhase));
                const float nz = noise.next (dsp::ColouredNoise::White);
                float mono = rustle.processBandNorm (nz) * rustleAmp * swing * 3.0f;
                mono += drag.processBandNorm (noise.next (dsp::ColouredNoise::Pink) * 3.0f) * dragAmp * (0.6f + 0.4f * dragWalk.advance (1)) * (gait == 0 ? (0.5f + 0.5f * swing) : swing);
                const float boom = bodyBoom.process (boomIn) * 0.8f; boomIn = 0.0f;
                l[i + k] = mono + boom; r[i + k] = mono + boom;
            }
            surface.render (l + i, r + i, chunk);
            i += chunk;
        }
    }

private:
    float jitterFor (int foot) noexcept { if (foot != lastJitterFoot) { lastJitterFoot = foot; jitterVal = rng.bipolar(); } return jitterVal; }

    void footfall (float force, const GenContext& ctx, float pan) noexcept
    {
        const float* p = ctx.phys;
        const float mass = p[0], impact = p[3], foot = p[4], fric = p[6];
        const float f = clamp (force * impact * (0.35f + 0.65f * mass) * ctx.velocity, 0.0f, 1.6f);
        const float contactMs = 3.0f + foot * 18.0f + mass * 14.0f;
        surface.trigger (f, contactMs, 1.0f - foot * 0.6f, fric, pan);
        boomIn += f * mass * mass * 0.9f;
    }

    float sr = 48000.0f, cyclePhase = 0.0f, boomIn = 0.0f, jitterVal = 0.0f;
    int nextFoot = 0, suspension = 0, lastJitterFoot = -1;
    bool pendingJump = false, landingDue = false;
    Rng rng;
    phys::SurfaceModel surface;
    dsp::ModalBank<2> bodyBoom;
    dsp::ColouredNoise noise;
    dsp::SVF rustle, drag;
    RandomWalk dragWalk;
};
} // namespace natura
