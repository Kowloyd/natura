// NATURA — GRANULAR FREEZE, TIME WARP, GLITCH / STUTTER.
#pragma once
#include "Effect.h"
#include "../DSP/DelayLine.h"

namespace natura
{
//==============================================================================
class GranularFreeze final : public Effect
{
public:
    using Effect::Effect;
    static constexpr int kMaxGrains = 48;
    void prepare (double sampleRate, int) override { sr = sampleRate; buf.prepare ((int) (4.2 * sampleRate)); rng.setSeed (0x6A41u); reset(); }
    void reset() override { buf.clear(); for (auto& g : grains) g.on = false; timer = 0; }

    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext&) noexcept override
    {
        const float sizeS = P (ps, 0) * 0.001f, density = P (ps, 1), position = P (ps, 2), pitch = P (ps, 3);
        const float random = P (ps, 4), reverse = P (ps, 5); const bool freeze = PI (ps, 6) == 1;
        const int len = std::max (64, (int) (sizeS * sr));
        const double maxBack = 3.5 * sr;
        const float overlap = std::max (1.0f, density * sizeS);
        const float norm = 1.0f / std::sqrt (overlap);
        for (int i = 0; i < n; ++i)
        {
            if (! freeze) buf.write (l[i], r[i]);
            if (--timer <= 0)
            {
                timer = std::max (1, (int) (sr / std::max (1.0f, density) * (1.0f + random * 0.8f * rng.bipolar())));
                for (auto& g : grains)
                    if (! g.on)
                    {
                        g.on = true; g.t = 0; g.len = (int) (len * (1.0f + random * 0.5f * rng.bipolar()));
                        const double back = position * maxBack + g.len * 2.0 + random * 0.25 * sr * rng.uniform();
                        g.pos = (double) buf.position() - std::min (back, (double) buf.length() - 2.0 * g.len - 8.0);
                        const float st = pitch + random * 0.7f * rng.bipolar();
                        g.inc = std::exp2 (st / 12.0f) * (rng.uniform() < reverse ? -1.0 : 1.0);
                        if (g.inc < 0) g.pos += g.len * std::abs (g.inc);
                        g.pan = random * rng.bipolar();
                        break;
                    }
            }
            float a = 0, b = 0;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const float w = 0.5f - 0.5f * std::cos (kTwoPi * (float) g.t / (float) g.len);
                float x, y; buf.read (g.pos, x, y);
                a += x * w * (1.0f - 0.5f * g.pan); b += y * w * (1.0f + 0.5f * g.pan);
                g.pos += g.inc;
                if (++g.t >= g.len) g.on = false;
            }
            l[i] = a * norm; r[i] = b * norm;
        }
    }
private:
    struct Grain { bool on = false; int t = 0, len = 0; double pos = 0, inc = 1; float pan = 0; };
    dsp::RingBuffer buf;
    std::array<Grain, kMaxGrains> grains;
    int timer = 0;
    Rng rng;
};

//==============================================================================
/** Real-time time stretch / compression / reverse with pitch preserved (overlapping grains read a captured
    window at 1/stretch speed). Temporal scatter randomises grain read positions; feedback re-records output. */
class TimeWarp final : public Effect
{
public:
    using Effect::Effect;
    void prepare (double sampleRate, int) override { sr = sampleRate; buf.prepare ((int) (10.5 * sampleRate)); rng.setSeed (0x7177u); reset(); }
    void reset() override { buf.clear(); cursor = 0; segStart = 0; for (auto& g : grains) g.on = false; timer = 0; fbL = fbR = 0; }

    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext&) noexcept override
    {
        const float stretch = P (ps, 0), windowS = P (ps, 1); const bool rev = PI (ps, 2) == 1;
        const float grainS = P (ps, 3) * 0.001f, scatter = P (ps, 4), feedback = P (ps, 5);
        const double W = windowS * sr;
        const int glen = std::max (64, (int) (grainS * sr));
        for (int i = 0; i < n; ++i)
        {
            buf.write (l[i] + fbL * feedback, r[i] + fbR * feedback);
            cursor += 1.0 / stretch;
            if (cursor >= W) { cursor = 0.0; segStart = (double) buf.position() - W; }
            if (--timer <= 0)
            {
                timer = glen / 2;
                for (auto& g : grains)
                    if (! g.on)
                    {
                        g.on = true; g.t = 0; g.len = glen;
                        double c = rev ? (W - cursor) : cursor;
                        c += scatter * 0.25 * W * rng.bipolar();
                        g.pos = segStart + std::fmod (std::max (0.0, c), W);
                        g.inc = rev ? -1.0 : 1.0;
                        break;
                    }
            }
            float a = 0, b = 0;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const float w = std::sin (kPi * (float) g.t / (float) g.len);
                float x, y; buf.read (g.pos, x, y);
                a += x * w; b += y * w;
                g.pos += g.inc;
                if (++g.t >= g.len) g.on = false;
            }
            l[i] = a * 0.7071f; r[i] = b * 0.7071f;
            fbL = fastTanh (l[i]); fbR = fastTanh (r[i]);
        }
    }
private:
    struct Grain { bool on = false; int t = 0, len = 0; double pos = 0, inc = 1; };
    dsp::RingBuffer buf;
    std::array<Grain, 6> grains;
    double cursor = 0, segStart = 0;
    int timer = 0;
    float fbL = 0, fbR = 0;
    Rng rng;
};

//==============================================================================
/** Tempo-synced buffer repetition with probability, reverse / pitch randomisation and digital fragmentation. */
class GlitchStutter final : public Effect
{
public:
    using Effect::Effect;
    void prepare (double sampleRate, int) override { sr = sampleRate; buf.prepare ((int) (6.0 * sampleRate)); rng.setSeed (0x611Cu); reset(); }
    void reset() override { buf.clear(); active = false; freePhase = 0; lastDivIndex = -1; holdCount = 0; }

    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext& ctx) noexcept override
    {
        const int division = PI (ps, 0); const float prob = P (ps, 1); const int repeats = std::max (1, PI (ps, 2));
        const float fragment = P (ps, 3);
        randomAmt = P (ps, 4); reverseAmt = P (ps, 5);
        const auto& t = ctx.transport;
        const double beats = kSyncDivisionBeats[(size_t) clamp (division, 0, 15)];
        const double divSamples = std::max (64.0, beats * 60.0 / std::max (20.0, t.bpm) * sr);
        const double samplesPerBeat = 60.0 / std::max (20.0, t.bpm) * sr;
        const int crushHold = 1 + (int) (fragment * fragment * 40.0f);
        const float bits = 16.0f - fragment * 13.0f, q = std::exp2 (bits);
        for (int i = 0; i < n; ++i)
        {
            buf.write (l[i], r[i]);
            // division clock: host-locked when playing, internal otherwise
            double divPos;
            if (t.isPlaying && t.hasPpq) divPos = (t.ppqAtBlockStart + (double) i / samplesPerBeat) / beats;
            else { freePhase += 1.0 / divSamples; divPos = freePhase; }
            const long long divIndex = (long long) std::floor (divPos);
            if (divIndex != lastDivIndex)
            {
                lastDivIndex = divIndex;
                active = rng.uniform() < prob;
                if (active)
                {
                    sliceLen = std::max (32.0, divSamples / repeats);
                    sliceStart = (double) buf.position() - sliceLen;       // most recent slice
                    sliceT = 0.0; repeatIdx = 0; newRepeat();
                }
            }
            float a = l[i], b = r[i];
            if (active)
            {
                double pos = sliceDir > 0 ? sliceStart + sliceT * sliceRate : sliceStart + sliceLen - sliceT * sliceRate;
                buf.read (pos, a, b);
                const double fadeLen = std::min (sliceLen * 0.5, 0.002 * sr);
                const float w = (float) std::min (1.0, std::min (sliceT / fadeLen, (sliceLen / sliceRate - sliceT) / fadeLen));
                a *= std::max (0.0f, w); b *= std::max (0.0f, w);
                sliceT += 1.0;
                if (sliceT * sliceRate >= sliceLen) { sliceT = 0.0; ++repeatIdx; newRepeat(); }
            }
            if (fragment > 0.0f)
            {
                if (++holdCount >= crushHold) { holdCount = 0; heldA = std::round (a * q) / q; heldB = std::round (b * q) / q; }
                a = heldA; b = heldB;
            }
            l[i] = a; r[i] = b;
        }
    }
private:
    void newRepeat() noexcept
    {
        sliceDir = rng.uniform() < reverseAmt ? -1 : 1;
        sliceRate = rng.uniform() < randomAmt ? (rng.chance (0.5f) ? 2.0 : 0.5) : 1.0;
    }
    dsp::RingBuffer buf;
    bool active = false;
    double freePhase = 0, sliceStart = 0, sliceLen = 1000, sliceT = 0, sliceRate = 1.0;
    long long lastDivIndex = -1;
    int repeatIdx = 0, sliceDir = 1, holdCount = 0;
    float heldA = 0, heldB = 0, randomAmt = 0.3f, reverseAmt = 0.2f;
    Rng rng;
};
} // namespace natura
