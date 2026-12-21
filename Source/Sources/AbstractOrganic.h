// NATURA — SOURCE 08: ABSTRACT ORGANIC
//
// Experimental procedural organism:
//  * Four cyclically phase-modulated operators (op i modulated by op i+1) form a non-linear coupled system.
//    Harmonicity morphs operator ratios from integer (harmonic, tonal) to inharmonic (bell / metallic / alien).
//  * A Lorenz attractor (integrated at control rate, speed = Growth) drives the coupling indices, ratios,
//    formant position and stereo motion: deterministic chaos = "living", never-repeating movement.
//  * Vocal-tract-like formant body (3 resonances) morphing along A–E–I–O–U (Morph), excited by the drone and
//    by breath noise → biological drones, growls, throat-like textures.
//  * Texture: chirping micro-events (bio-chatter) whose density follows Complexity × Texture.
//  * Mutation: slow random walks on all internal structure; Feedback: operator self-coupling depth.
#pragma once
#include "SourceGenerator.h"
#include "../DSP/NoiseColours.h"
#include "../DSP/Oscillators.h"

namespace natura
{
class AbstractOrganic final : public SourceGenerator
{
public:
    void prepare (double sampleRate, uint32_t seed) override
    {
        sr = (float) sampleRate; rng.setSeed (seed);
        for (int k = 0; k < 4; ++k) { mut[k].prepare (sampleRate); mut[k].seed (seed + 13u * (uint32_t) k); mut[k].setRate (0.1f); }
        for (auto& f : formL) { f.prepare (sampleRate); f.setMode (dsp::SVF::Mode::BandPass); }
        for (auto& f : formR) { f.prepare (sampleRate); f.setMode (dsp::SVF::Mode::BandPass); }
        noise.prepare (sampleRate, seed ^ 0xB1u);
        chatter.prepare (sampleRate);
        dcL.reset(); dcR.reset();
    }
    void start (const GenContext&) override
    {
        lx = 0.1f + 0.01f * rng.bipolar(); ly = 0.0f; lz = 20.0f;
        for (auto& ph : opPhase) ph = rng.uniform();
        for (auto& o : opOut) o = 0.0f;
    }
    void triggerEvent (float strength, const GenContext&) override
    {
        // perturb the attractor: a sudden "reaction" of the organism
        lx += strength * 8.0f * rng.bipolar(); ly += strength * 8.0f * rng.bipolar();
        for (int k = 0; k < 8; ++k)
            chatter.spawn (rng.range (300.0f, 3000.0f), rng.bipolar() * 4000.0f, 0.08f * strength, rng.range (0.02f, 0.12f), rng.bipolar());
    }

    void render (float* l, float* r, int n, const GenContext& ctx) noexcept override
    {
        const float* p = ctx.phys;
        const float complexity = p[0], chaos = p[1], morph = p[2], drone = p[3], growth = p[4];
        const float mutation = p[5], harmonicity = p[6], feedback = p[7], texture = p[8], breath = p[9];
        const float dt = (float) n / sr;
        const float inten = ctx.intensity();

        // --- Lorenz attractor (sigma 10, rho 28, beta 8/3), time scaled by Growth ---
        const float h = dt * (0.05f + growth * 1.6f) * ctx.speed();
        const int steps = 4;
        for (int s = 0; s < steps; ++s)
        {
            const float hs = h / (float) steps;
            const float dx = 10.0f * (ly - lx), dy = lx * (28.0f - lz) - ly, dz = lx * ly - 2.6667f * lz;
            lx += dx * hs; ly += dy * hs; lz += dz * hs;
        }
        if (! std::isfinite (lx) || std::abs (lx) > 200.0f) { lx = 0.1f; ly = 0.0f; lz = 20.0f; }
        const float cx = clamp (lx / 20.0f, -1.0f, 1.0f), cy = clamp (ly / 27.0f, -1.0f, 1.0f), cz = clamp ((lz - 25.0f) / 25.0f, -1.0f, 1.0f);

        float m[4];
        for (int k = 0; k < 4; ++k) { mut[k].setRate (0.05f + growth * 0.8f); m[k] = mut[k].advance (n) * mutation; }

        // --- operator ratios: harmonic ↔ inharmonic ---
        static const float harm[4] { 1.0f, 2.0f, 3.0f, 5.0f };
        static const float inh[4]  { 1.0f, 2.756f, 4.07f, 6.53f };
        const float base = ctx.noteHz * ctx.freqScale() * (1.0f + 0.01f * ctx.micro);
        int ops = 2 + (int) std::lround (complexity * 2.0f);
        float inc[4], idx[4];
        for (int k = 0; k < 4; ++k)
        {
            const float ratio = lerp (harm[k], inh[k], harmonicity) * (1.0f + 0.03f * m[k] + 0.02f * chaos * cx);
            inc[k] = std::min (0.45f, base * ratio / sr);
            idx[k] = feedback * 2.5f * (1.0f + chaos * (k % 2 == 0 ? cx : cy)) * (k < ops - 1 ? 1.0f : 0.0f);
        }

        // --- formant body: A E I O U ---
        static const float vowels[5][3] { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 350, 2300, 3000 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
        const float vpos = clamp (morph + 0.25f * mutation * cz + 0.1f * m[0], 0.0f, 1.0f) * 4.0f;
        const int v0 = std::min (3, (int) vpos); const float vf = vpos - (float) v0;
        const float fScale = std::sqrt (ctx.freqScale());
        for (int k = 0; k < 3; ++k)
        {
            const float fq = std::min (sr * 0.45f, lerp (vowels[v0][k], vowels[v0 + 1][k], vf) * fScale);
            const float q = 4.0f + ctx.resonance * 16.0f;
            formL[k].setQ (fq, q); formR[k].setQ (fq * (1.0f + 0.02f * cy), q);
        }
        const float pan = cx * chaos * 0.6f;
        float gl, gr; panGains (pan, gl, gr);
        const float droneAmp = drone * (0.3f + 0.7f * inten) * 0.5f;
        const float breathAmp = breath * (0.3f + 0.7f * inten) * 0.6f;
        const float chatterRate = complexity * texture * 160.0f * (0.2f + inten);
        const float ring = complexity * 0.5f;

        for (int i = 0; i < n; ++i)
        {
            // cyclic phase modulation: op[k] modulated by previous output of op[k+1]
            float out[4];
            for (int k = 0; k < 4; ++k)
            {
                const float mod = idx[k] * opOut[(k + 1) & 3];
                out[k] = fastSin (kTwoPi * opPhase[k] + mod);
                opPhase[k] += inc[k]; if (opPhase[k] >= 1.0f) opPhase[k] -= 1.0f;
            }
            for (int k = 0; k < 4; ++k) opOut[k] = out[k];
            float d = out[0] + 0.5f * out[1] * (ops > 2 ? 1.0f : 0.3f) + ring * out[0] * out[2];
            d = fastTanh (d * (1.0f + feedback)) * droneAmp;
            const float br = noise.pink() * 3.0f * breathAmp;
            const float ex = d + br;
            float fl = 0.0f, fr = 0.0f;
            for (int k = 0; k < 3; ++k) { const float g = k == 0 ? 1.0f : (k == 1 ? 0.7f : 0.4f); fl += formL[k].processBandNorm (ex) * g; fr += formR[k].processBandNorm (ex) * g; }
            const float body = 0.4f + 0.6f * ctx.resonance;
            float sl = (d * (1.0f - body) + fl * body * 2.0f) * gl * 1.4f;
            float srr = (d * (1.0f - body) + fr * body * 2.0f) * gr * 1.4f;
            if (rng.uniform() < chatterRate / sr)
                chatter.spawn (rng.range (250.0f, 4000.0f) * fScale, rng.bipolar() * 6000.0f, texture * rng.range (0.03f, 0.12f), rng.range (0.01f, 0.08f), rng.bipolar());
            chatter.process (sl, srr);
            l[i] = dcL.process (sl) * ctx.velocity; r[i] = dcR.process (srr) * ctx.velocity;
        }
    }

private:
    float sr = 48000.0f, lx = 0.1f, ly = 0.0f, lz = 20.0f;
    std::array<float, 4> opPhase {}, opOut {};
    RandomWalk mut[4];
    dsp::SVF formL[3], formR[3];
    dsp::ColouredNoise noise;
    dsp::ChirpPool<24> chatter;
    dsp::DCBlocker dcL, dcR;
    Rng rng;
};
} // namespace natura
