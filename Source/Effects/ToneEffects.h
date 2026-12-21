// NATURA — RESONATOR, FREQUENCY SHIFTER, PITCH DIMENSION, SUB HARMONIC GENERATOR.
#pragma once
#include "Effect.h"
#include "../DSP/Oscillators.h"
#include "../DSP/DelayLine.h"

namespace natura
{
//==============================================================================
/** Physical modal resonator: 8 modes per channel, material-specific mode ratios and internal damping. */
class Resonator final : public Effect
{
public:
    using Effect::Effect;
    void prepare (double sampleRate, int) override { sr = sampleRate; bankL.prepare (sampleRate); bankR.prepare (sampleRate); lastKey = -1.0f; }
    void reset() override { bankL.reset(); bankR.reset(); }
    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext&) noexcept override
    {
        static const float ratios[4][8] = {
            { 1.0f, 2.756f, 5.404f, 8.933f, 13.34f, 18.64f, 24.81f, 31.87f },   // Metal (free bar)
            { 1.0f, 2.57f, 4.2f, 6.1f, 8.3f, 10.8f, 13.6f, 16.7f },             // Wood
            { 1.0f, 2.32f, 4.25f, 6.63f, 9.38f, 12.6f, 16.2f, 20.3f },           // Glass
            { 1.0f, 1.51f, 2.01f, 2.93f, 3.42f, 4.17f, 5.09f, 6.31f } };         // Organic (clustered, formant-like)
        static const float decayMul[4][8] = {
            { 1.0f, .9f, .8f, .7f, .6f, .5f, .45f, .4f }, { 1.0f, .5f, .3f, .2f, .14f, .1f, .08f, .06f },
            { 1.0f, .95f, .85f, .75f, .65f, .55f, .5f, .45f }, { 1.0f, .8f, .7f, .55f, .45f, .4f, .32f, .25f } };
        static const float gains[4][8] = {
            { 1.0f, .8f, .6f, .5f, .4f, .3f, .25f, .2f }, { 1.0f, .7f, .45f, .3f, .2f, .12f, .08f, .05f },
            { 1.0f, .9f, .75f, .6f, .5f, .4f, .3f, .25f }, { 1.0f, .9f, .8f, .6f, .5f, .4f, .3f, .2f } };
        const int mat = clamp (PI (ps, 0), 0, 3);
        const float freq = P (ps, 1), decay = P (ps, 2), damping = P (ps, 3), drive = P (ps, 4), spread = P (ps, 5);
        const float key = (float) mat * 1.0e6f + freq * 7.0f + decay * 131.0f + damping * 977.0f + spread * 3.0f;
        if (key != lastKey)
        {
            float d[8]; for (int k = 0; k < 8; ++k) d[k] = decayMul[mat][k];
            bankL.configure (freq, ratios[mat], d, gains[mat], 8, decay, damping);
            float rr[8]; for (int k = 0; k < 8; ++k) rr[k] = ratios[mat][k] * (1.0f + spread * 0.025f * (float) (k + 1) / 8.0f);
            bankR.configure (freq * (1.0f + spread * 0.012f), rr, d, gains[mat], 8, decay, damping);
            lastKey = key;
        }
        const float g = 1.0f + drive * 8.0f, out = 0.12f / (1.0f + drive);
        for (int i = 0; i < n; ++i)
        {
            l[i] = fastTanh (bankL.process (fastTanh (l[i] * g)) * out) ;
            r[i] = fastTanh (bankR.process (fastTanh (r[i] * g)) * out);
        }
    }
private:
    dsp::ModalBank<8> bankL, bankR;
    float lastKey = -1.0f;
};

//==============================================================================
/** Single-sideband frequency shifter (IIR Hilbert transformer, Olli Niemitalo's 8-allpass design). */
class FrequencyShifter final : public Effect
{
public:
    using Effect::Effect;
    void prepare (double sampleRate, int) override { sr = sampleRate; reset(); }
    void reset() override { for (auto& h : hil) h.reset(); phL = phR = modPh = 0.0; fbL = fbR = 0; }
    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext&) noexcept override
    {
        const float shift = P (ps, 0), modDepth = P (ps, 1), modRate = P (ps, 2), stereo = P (ps, 3), fb = P (ps, 4);
        for (int i = 0; i < n; ++i)
        {
            modPh += modRate / sr; if (modPh >= 1.0) modPh -= 1.0;
            const float s = shift + modDepth * std::sin (kTwoPi * (float) modPh);
            phL += (s) / sr; phR += (s + stereo) / sr;
            phL -= std::floor (phL); phR -= std::floor (phR);
            l[i] = shiftSample (hil[0], l[i] + fbL * fb, (float) phL); fbL = fastTanh (l[i]);
            r[i] = shiftSample (hil[1], r[i] + fbR * fb, (float) phR); fbR = fastTanh (r[i]);
        }
    }
private:
    struct Hilbert
    {
        // each allpass: y[n] = a²(x[n] + y[n-2]) - x[n-2]
        struct AP { float a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0; float process (float x) noexcept { const float y = a2 * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = flushDenormal (y); return y; } };
        AP a[4], b[4]; float delayB = 0;
        Hilbert()
        {
            const float ca[4] { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
            const float cb[4] { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
            for (int k = 0; k < 4; ++k) { a[k].a2 = ca[k] * ca[k]; b[k].a2 = cb[k] * cb[k]; }
        }
        void reset() noexcept { for (auto& x : a) x.x1 = x.x2 = x.y1 = x.y2 = 0; for (auto& x : b) x.x1 = x.x2 = x.y1 = x.y2 = 0; delayB = 0; }
        void process (float x, float& re, float& im) noexcept
        {
            float ya = x, yb = x;
            for (auto& s : a) ya = s.process (ya);
            for (auto& s : b) yb = s.process (yb);
            re = ya; im = delayB; delayB = yb;    // path B carries an extra one-sample delay
        }
    };
    static float shiftSample (Hilbert& h, float x, float phase) noexcept
    {
        float re, im; h.process (x, re, im);
        const float a = kTwoPi * phase;
        return re * std::cos (a) - im * std::sin (a);
    }
    std::array<Hilbert, 2> hil;
    double phL = 0, phR = 0, modPh = 0;
    float fbL = 0, fbR = 0;
};

//==============================================================================
/** Delay-line pitch shifter: two crossfaded taps sweeping a window (classic rotating-tape principle). */
class PitchShifterCore
{
public:
    void prepare (double sampleRate) { sr = (float) sampleRate; line.prepare ((int) (0.25 * sampleRate)); phase = 0.0f; }
    void reset() { line.reset(); phase = 0.0f; }
    void push (float x) noexcept { line.push (x); }
    float read (float semitones, float windowMs) noexcept
    {
        const float ratio = std::exp2 (semitones / 12.0f);
        const float W = std::max (64.0f, windowMs * 0.001f * sr);
        phase += (1.0f - ratio) / W;
        phase -= std::floor (phase);
        float p2 = phase + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
        const float d1 = 2.0f + phase * W, d2 = 2.0f + p2 * W;
        const float s1 = std::sin (kPi * phase), w1 = s1 * s1, w2 = 1.0f - w1;   // sin² / cos² : constant gain
        return line.read (d1) * w1 + line.read (d2) * w2;
    }
private:
    dsp::DelayLine line;
    float sr = 48000.0f, phase = 0.0f;
};

class PitchDimension final : public Effect
{
public:
    using Effect::Effect;
    void prepare (double sampleRate, int) override { sr = sampleRate; for (auto& p : primary) p.prepare (sampleRate); for (auto& p : harm) p.prepare (sampleRate); modPh = 0; }
    void reset() override { for (auto& p : primary) p.reset(); for (auto& p : harm) p.reset(); }
    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext&) noexcept override
    {
        const float shift = P (ps, 0), interval = P (ps, 1), harmony = P (ps, 2), micro = P (ps, 3) / 100.0f;
        const float modRate = P (ps, 4), modDepth = P (ps, 5) / 100.0f, window = P (ps, 6);
        for (int i = 0; i < n; ++i)
        {
            modPh += modRate / sr; if (modPh >= 1.0) modPh -= 1.0;
            const float pm = modDepth * std::sin (kTwoPi * (float) modPh);
            primary[0].push (l[i]); primary[1].push (r[i]); harm[0].push (l[i]); harm[1].push (r[i]);
            const float a = primary[0].read (shift + micro + pm, window);
            const float b = primary[1].read (shift - micro - pm, window);
            const float ha = harmony > 0.0f ? harm[0].read (shift + interval + micro * 0.5f, window) : 0.0f;
            const float hb = harmony > 0.0f ? harm[1].read (shift + interval - micro * 0.5f, window) : 0.0f;
            l[i] = a + ha * harmony; r[i] = b + hb * harmony;
        }
    }
private:
    std::array<PitchShifterCore, 2> primary, harm;
    double modPh = 0;
};

//==============================================================================
/** Sub-harmonic synthesiser (octave-divider principle): low-passed input → Schmitt-trigger zero crossings →
    flip-flop dividers (f/2, f/4) → shaped by the input envelope → filtered to a round sub; plus low-end enhance. */
class SubHarmonic final : public Effect
{
public:
    using Effect::Effect;
    void prepare (double sampleRate, int) override
    {
        sr = sampleRate;
        for (auto* f : { &det1, &det2, &out1, &out2, &enh }) { f->prepare (sampleRate); f->setMode (dsp::SVF::Mode::LowPass); }
        env.prepare (sampleRate, 4.0f, 90.0f);
        reset();
    }
    void reset() override { for (auto* f : { &det1, &det2, &out1, &out2, &enh }) f->reset(); env.reset(); ff1 = ff2 = 1.0f; armed = true; }
    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext&) noexcept override
    {
        const float freq = P (ps, 0), intensity = P (ps, 1), oct = P (ps, 2), enhance = P (ps, 3), drive = P (ps, 4);
        det1.set (freq, 0.1f); det2.set (freq, 0.1f);
        out1.set (freq * 0.55f, 0.15f); out2.set (freq * 0.55f, 0.15f);
        enh.set (110.0f, 0.3f);
        const float dg = 1.0f + drive * 6.0f;
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]);
            const float d = det2.process (det1.process (m));
            const float e = env.process (d);
            const float thr = 0.05f * e + 1.0e-5f;            // hysteresis scales with level
            if (armed && d > thr) { armed = false; ff1 = -ff1; if (ff1 > 0.0f) ff2 = -ff2; }
            else if (! armed && d < -thr) armed = true;
            float sub = (ff1 * (1.0f - oct) + ff2 * oct) * e * 2.0f;
            sub = out2.process (out1.process (sub));
            const float low = enh.process (m);
            const float boost = fastTanh (low * dg) / dg * enhance * 2.0f;
            const float add = fastTanh (sub * intensity * 3.0f * dg) / dg + boost;
            l[i] += add; r[i] += add;
        }
    }
private:
    dsp::SVF det1, det2, out1, out2, enh;
    dsp::EnvelopeFollower env;
    float ff1 = 1.0f, ff2 = 1.0f; bool armed = true;
};
} // namespace natura
