// NATURA — SOURCE 06: WIND & AIR
//
//  * Wind speed U(t) = Strength × gust process × turbulence. Gusts: stochastic targets at Gust Rate with fast
//    rise / slow fall (asymmetric, like real gust fronts); turbulence: band-limited random walk.
//  * Body: decorrelated stereo noise through a band-pass + low-pass whose cut-offs rise with U.
//  * Airflow: high hiss ∝ U².  Air Pressure: sub-80 Hz rumble ∝ U.
//  * Whistling: Aeolian tones — vortex shedding off obstacles, f = St·U/d (Strouhal ≈ 0.2). Three high-Q
//    resonators excited by turbulence noise follow U, so pitch "howls" with every gust. Whistle Focus = Q.
//  * Atmospheric Movement: slow random panning / decorrelation of the components.
#pragma once
#include "SourceGenerator.h"
#include "../DSP/NoiseColours.h"

namespace natura
{
class WindAir final : public SourceGenerator
{
public:
    void prepare (double sampleRate, uint32_t seed) override
    {
        sr = (float) sampleRate; rng.setSeed (seed);
        nL.prepare (sampleRate, seed ^ 0x91u); nR.prepare (sampleRate, seed ^ 0x92u); nW.prepare (sampleRate, seed ^ 0x93u);
        for (auto* f : { &bodyL, &bodyR }) { f->prepare (sampleRate); f->setMode (dsp::SVF::Mode::BandPass); }
        for (auto* f : { &lpL, &lpR }) { f->prepare (sampleRate); f->setMode (dsp::SVF::Mode::LowPass); }
        for (auto* f : { &hissL, &hissR }) { f->prepare (sampleRate); f->setMode (dsp::SVF::Mode::HighPass); }
        rumble.prepare (sampleRate); rumble.setMode (dsp::SVF::Mode::LowPass);
        for (int k = 0; k < 3; ++k)
        {
            whistle[k].prepare (sampleRate); whistle[k].setMode (dsp::SVF::Mode::BandPass);
            whistlePan[k].prepare (sampleRate); whistlePan[k].seed (seed + 31u * (uint32_t) k); whistlePan[k].setRate (0.15f + 0.1f * (float) k);
            whistleWobble[k].prepare (sampleRate); whistleWobble[k].seed (seed + 77u * (uint32_t) k); whistleWobble[k].setRate (1.3f + 0.7f * (float) k);
        }
        turbWalk.prepare (sampleRate); turbWalk.seed (seed ^ 0x94u); turbWalk.setRate (6.0f);
        moveWalk.prepare (sampleRate); moveWalk.seed (seed ^ 0x95u); moveWalk.setRate (0.12f);
        gust = 0.0f; gustTarget = 0.0f; gustTimer = 0.0f;
    }
    void start (const GenContext&) override { gustTimer = 0.0f; }
    void triggerEvent (float strength, const GenContext&) override { gustTarget = clamp (0.6f + 0.6f * strength, 0.0f, 1.4f); gustTimer = 1.0f; }

    void render (float* l, float* r, int n, const GenContext& ctx) noexcept override
    {
        const float* p = ctx.phys;
        const float strength = p[0], gustiness = p[1], gustRate = p[2], whistleAmt = p[3], whistlePitch = p[4];
        const float focus = p[5], turb = p[6], pressure = p[7], airflow = p[8], movement = p[9];
        const float dt = (float) n / sr;

        // --- gust process (control rate) ---
        gustTimer -= dt * gustRate * ctx.speed();
        if (gustTimer <= 0.0f)
        {
            const float u = rng.uniform();
            gustTarget = u < 0.35f ? -0.5f * rng.uniform() : std::pow (rng.uniform(), 0.7f);
            gustTimer = rng.range (0.4f, 1.6f);
        }
        const float rise = 1.0f - std::exp (-dt * gustRate * 6.0f), fall = 1.0f - std::exp (-dt * gustRate * 1.8f);
        gust += (gustTarget - gust) * (gustTarget > gust ? rise : fall);
        const float turbV = turbWalk.advance (n) * turb * 0.35f;
        const float inten = ctx.intensity();
        const float U = clamp (strength * (0.25f + 1.1f * inten) * (1.0f + gustiness * gust) * (1.0f + turbV + 0.1f * ctx.micro), 0.0f, 2.0f);
        uSmooth += (U - uSmooth) * (1.0f - std::exp (-dt * 20.0f));
        const float u = uSmooth;

        const float fs = ctx.freqScale();
        const float bodyHz = std::min (sr * 0.45f, (180.0f + u * 1300.0f) * fs);
        bodyL.set (bodyHz, 0.15f + ctx.resonance * 0.5f); bodyR.set (bodyHz * 1.07f, 0.15f + ctx.resonance * 0.5f);
        const float lpHz = std::min (sr * 0.45f, (400.0f + u * (1000.0f + airflow * 7000.0f)) * std::sqrt (fs));
        lpL.set (lpHz, 0.05f); lpR.set (lpHz, 0.05f);
        hissL.set (std::min (sr * 0.45f, 4500.0f), 0.05f); hissR.set (std::min (sr * 0.45f, 4700.0f), 0.05f);
        rumble.set (70.0f, 0.2f);

        // Aeolian tones: f = St * U / d  — obstacle size mapped from Whistle Pitch; three obstacles.
        static const float ratios[3] { 1.0f, 1.47f, 2.03f };
        const float wq = 12.0f + focus * focus * 160.0f;
        const float wBase = (280.0f + whistlePitch * 2400.0f) * (0.45f + 0.75f * u) * fs * ctx.noteRatio;
        float wpL[3], wpR[3];
        for (int k = 0; k < 3; ++k)
        {
            const float wf = std::min (sr * 0.45f, wBase * ratios[k] * (1.0f + 0.015f * whistleWobble[k].advance (n)));
            whistle[k].setQ (wf, wq);
            const float pan = whistlePan[k].advance (n) * movement;
            panGains (pan, wpL[k], wpR[k]);
        }
        const float whistleGain = whistleAmt * u * u * std::sqrt (wq) * 0.07f;
        const float mv = moveWalk.advance (n) * movement * 0.5f;
        const float bodyAmp = std::pow (u, 1.5f) * 0.55f, hissAmp = airflow * u * u * 0.12f, rumbleAmp = pressure * u * 0.6f;
        const float decor = 0.5f + 0.5f * movement;

        for (int i = 0; i < n; ++i)
        {
            const float a = nL.pink() * 3.0f, b = nR.pink() * 3.0f;
            const float mixL = a * decor + b * (1.0f - decor), mixR = b * decor + a * (1.0f - decor);
            float sl = lpL.process (bodyL.processBandNorm (mixL) * 1.5f + mixL * 0.25f) * bodyAmp * (1.0f - mv);
            float srr = lpR.process (bodyR.processBandNorm (mixR) * 1.5f + mixR * 0.25f) * bodyAmp * (1.0f + mv);
            sl += hissL.process (nL.white()) * hissAmp; srr += hissR.process (nR.white()) * hissAmp;
            const float rb = rumble.process (nW.next (dsp::ColouredNoise::Brown)) * rumbleAmp;
            sl += rb; srr += rb;
            const float ex = nW.white();
            for (int k = 0; k < 3; ++k)
            {
                const float w = whistle[k].processBandNorm (ex) * whistleGain * (k == 0 ? 1.0f : 0.6f);
                sl += w * wpL[k]; srr += w * wpR[k];
            }
            l[i] = sl * ctx.velocity; r[i] = srr * ctx.velocity;
        }
    }

private:
    float sr = 48000.0f, gust = 0, gustTarget = 0, gustTimer = 0, uSmooth = 0;
    Rng rng;
    dsp::ColouredNoise nL, nR, nW;
    dsp::SVF bodyL, bodyR, lpL, lpR, hissL, hissR, rumble, whistle[3];
    RandomWalk whistlePan[3], whistleWobble[3], turbWalk, moveWalk;
};
} // namespace natura
