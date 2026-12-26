// NATURA — CONVOLUTION / SPACE, DOPPLER MOTION, SPATIAL MOTION.
#pragma once
#include "Effect.h"
#include "../DSP/FFT.h"
#include "../DSP/DelayLine.h"
#include "../DSP/Filters.h"
#include <mutex>

namespace natura
{
//==============================================================================
/** Uniformly partitioned overlap-save convolution (stereo, true stereo IR L/R). Real-time safe:
    IRs are prepared on the message thread into the inactive slot and swapped atomically. */
class PartitionedConvolver
{
public:
    static constexpr int B = 512;            // partition / hop size (wet latency)
    static constexpr int kOrder = 10;        // FFT size 2B
    using cfloat = std::complex<float>;

    void prepare (double sampleRate, double maxSeconds)
    {
        fft.prepare (kOrder);
        maxParts = (int) std::ceil (maxSeconds * sampleRate / B) + 1;
        const size_t bins = (size_t) B + 1;
        for (auto& s : slots) for (auto& c : s.H) c.assign ((size_t) maxParts * bins, cfloat {});
        for (auto& c : fdl) c.assign ((size_t) maxParts * bins, cfloat {});
        for (int c = 0; c < 2; ++c) { inBuf[c].assign ((size_t) 2 * B, 0.0f); outBuf[c].assign ((size_t) B, 0.0f); }
        work.assign ((size_t) 2 * B, cfloat {}); acc.assign (bins, cfloat {});
        fill = 0; fdlPos = 0;
        for (auto& s : slots) s.parts = 0;
    }

    /** Message thread. Returns false if a previous IR has not been picked up yet (try later). */
    bool loadIR (const float* irL, const float* irR, int len)
    {
        if (! prepared() || irL == nullptr || irR == nullptr || len <= 0) return false;   // not prepared yet: try again later
        if (pending.load (std::memory_order_acquire)) return false;
        const int target = 1 - active.load (std::memory_order_acquire);
        auto& s = slots[(size_t) target];
        const int parts = std::min (maxParts, (len + B - 1) / B);
        const size_t bins = (size_t) B + 1;
        std::vector<cfloat> tmp ((size_t) 2 * B);
        for (int c = 0; c < 2; ++c)
        {
            const float* ir = c == 0 ? irL : irR;
            for (int p = 0; p < parts; ++p)
            {
                std::fill (tmp.begin(), tmp.end(), cfloat {});
                for (int i = 0; i < B; ++i) { const int idx = p * B + i; if (idx < len) tmp[(size_t) i] = ir[idx]; }
                fft.perform (tmp.data(), false);
                for (size_t k = 0; k < bins; ++k) s.H[(size_t) c][(size_t) p * bins + k] = tmp[k];
            }
        }
        s.parts = parts;
        pending.store (true, std::memory_order_release);
        return true;
    }

    /** Audio thread, once per block. */
    void acquire() noexcept
    {
        if (pending.load (std::memory_order_acquire))
        {
            active.store (1 - active.load(), std::memory_order_release);
            pending.store (false, std::memory_order_release);
            for (auto& c : fdl) std::fill (c.begin(), c.end(), cfloat {});
        }
    }

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        inBuf[0][(size_t) (B + fill)] = inL; inBuf[1][(size_t) (B + fill)] = inR;
        outL = outBuf[0][(size_t) fill]; outR = outBuf[1][(size_t) fill];
        if (++fill >= B) { fill = 0; block(); }
    }
    bool hasIR() const noexcept { return slots[(size_t) active.load (std::memory_order_relaxed)].parts > 0; }
    bool prepared() const noexcept { return ! fdl[0].empty(); }

private:
    void block() noexcept
    {
        const auto& s = slots[(size_t) active.load (std::memory_order_relaxed)];
        const size_t bins = (size_t) B + 1;
        fdlPos = (fdlPos + maxParts - 1) % maxParts;
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 2 * B; ++i) work[(size_t) i] = inBuf[(size_t) c][(size_t) i];
            fft.perform (work.data(), false);
            for (size_t k = 0; k < bins; ++k) fdl[(size_t) c][(size_t) fdlPos * bins + k] = work[k];
            std::fill (acc.begin(), acc.end(), cfloat {});
            for (int p = 0; p < s.parts; ++p)
            {
                const size_t xi = (size_t) ((fdlPos + p) % maxParts) * bins, hi = (size_t) p * bins;
                const cfloat* X = &fdl[(size_t) c][xi];
                const cfloat* H = &s.H[(size_t) c][hi];
                for (size_t k = 0; k < bins; ++k) acc[k] += X[k] * H[k];
            }
            for (size_t k = 0; k < bins; ++k) work[k] = acc[k];
            for (int k = 1; k < B; ++k) work[(size_t) (2 * B - k)] = std::conj (acc[(size_t) k]);
            fft.perform (work.data(), true);
            const float norm = 1.0f / (2.0f * B);
            for (int i = 0; i < B; ++i) outBuf[(size_t) c][(size_t) i] = work[(size_t) (B + i)].real() * norm;   // overlap-save: keep 2nd half
            for (int i = 0; i < B; ++i) inBuf[(size_t) c][(size_t) i] = inBuf[(size_t) c][(size_t) (B + i)];
        }
    }

    struct Slot { std::array<std::vector<cfloat>, 2> H; int parts = 0; };
    dsp::FFT fft;
    std::array<Slot, 2> slots;
    std::array<std::vector<cfloat>, 2> fdl;
    std::array<std::vector<float>, 2> inBuf, outBuf;
    std::vector<cfloat> work, acc;
    std::atomic<int> active { 0 };
    std::atomic<bool> pending { false };
    int maxParts = 1, fill = 0, fdlPos = 0;
};

//==============================================================================
/** CONVOLUTION / SPACE: algorithmic 8-line modulated FDN, or true convolution with a procedurally generated
    (or user-loaded) impulse response. Receives the sources' Space Send bus as an additional input. */
class SpaceReverb final : public Effect
{
public:
    using Effect::Effect;
    static constexpr int kLines = 8;
    static constexpr double kMaxIrSeconds = 2.5;

    void prepare (double sampleRate, int) override
    {
        const std::lock_guard<std::mutex> lock (irMutex);   // never re-allocate while an IR is being written
        sr = sampleRate;
        for (auto& d : lines) d.prepare ((int) (0.25 * sampleRate) + 64);
        for (auto& f : damp) f.prepare (sampleRate);
        preL.prepare ((int) (0.26 * sampleRate)); preR.prepare ((int) (0.26 * sampleRate));
        conv.prepare (sampleRate, kMaxIrSeconds);
        rng.setSeed (0x5ACEu);
        reset();
    }
    void reset() override { for (auto& d : lines) d.reset(); for (auto& f : damp) f.reset(); preL.reset(); preR.reset(); modPh = 0; }

    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext& ctx) noexcept override
    {
        conv.acquire();
        const int mode = PI (ps, 0);
        const float size = P (ps, 1), decay = P (ps, 2), damping = P (ps, 3), predelay = P (ps, 4) * 0.001f;
        const float width = P (ps, 5), mod = P (ps, 6);
        // publish desired IR parameters for the message thread (procedural IR generation)
        if (mode == 1 && (std::abs (size - irSize.load()) > 1.0e-3f || std::abs (decay - irDecay.load()) > 1.0e-3f || std::abs (damping - irDamp.load()) > 1.0e-3f))
        { irSize.store (size); irDecay.store (decay); irDamp.store (damping); irDirty.store (true); }

        static const int base[kLines] { 1031, 1327, 1523, 1871, 2053, 2381, 2713, 3001 };
        const float scale = (0.25f + size * 1.5f) * (float) (sr / 48000.0);
        float len[kLines], g[kLines];
        for (int k = 0; k < kLines; ++k)
        {
            len[k] = (float) base[k] * scale;
            g[k] = std::pow (10.0f, -3.0f * len[k] / (std::max (0.1f, decay) * (float) sr));
            damp[k].setCutoff (20000.0f * std::pow (0.07f, damping));
        }
        const float pd = std::max (1.0f, predelay * (float) sr);
        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i] + (ctx.auxL ? ctx.auxL[i] : 0.0f);
            const float inR = r[i] + (ctx.auxR ? ctx.auxR[i] : 0.0f);
            preL.push (inL); preR.push (inR);
            const float xl = preL.read (pd), xr = preR.read (pd);
            float wl, wr;
            if (mode == 1 && conv.hasIR()) conv.process (xl, xr, wl, wr);
            else
            {
                modPh += 0.37 / sr; if (modPh >= 1.0) modPh -= 1.0;
                float o[kLines];
                for (int k = 0; k < kLines; ++k)
                {
                    const float m = mod * 6.0f * std::sin (kTwoPi * (float) modPh + (float) k * 0.785f);
                    o[k] = damp[k].lowpass (lines[(size_t) k].read (len[k] + m)) * g[k];
                }
                hadamard (o);
                for (int k = 0; k < kLines; ++k) lines[(size_t) k].push (flushDenormal (o[k] + ((k & 1) ? xr : xl) * 0.35f));
                wl = (o[0] + o[2] + o[4] + o[6]) * 0.5f; wr = (o[1] + o[3] + o[5] + o[7]) * 0.5f;
            }
            const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * width;
            l[i] = mid + side; r[i] = mid - side;
        }
    }

    // ---- message-thread side ----
    bool irNeedsUpdate() const noexcept { return irDirty.load() && ! userIR; }
    /** Generates a procedural stereo IR: exponentially decaying, frequency-dependent noise with early reflections. */
    void serviceIR()
    {
        const std::lock_guard<std::mutex> lock (irMutex);
        if (! irNeedsUpdate() || ! conv.prepared()) return;   // never before prepare(): buffers are not allocated yet
        const float size = irSize.load(), decay = irDecay.load(), damping = irDamp.load();
        const int len = std::min ((int) (kMaxIrSeconds * sr), (int) (std::max (0.2f, decay) * 1.2f * sr));
        std::vector<float> L ((size_t) len), R ((size_t) len);
        Rng g (0x1234567u);
        dsp::OnePole lpL, lpR; lpL.prepare (sr); lpR.prepare (sr);
        const float t60 = std::max (0.1f, decay);
        for (int i = 0; i < len; ++i)
        {
            const float t = (float) i / (float) sr;
            const float env = std::pow (10.0f, -3.0f * t / t60);
            const float cut = 18000.0f * std::pow (0.04f + 0.96f * (1.0f - damping), 1.0f + t * 3.0f / t60);
            lpL.setCutoff (cut); lpR.setCutoff (cut);
            L[(size_t) i] = lpL.lowpass (g.gaussian()) * env * 0.25f;
            R[(size_t) i] = lpR.lowpass (g.gaussian()) * env * 0.25f;
        }
        // early reflections (size dependent)
        for (int e = 0; e < 12; ++e)
        {
            const int pos = (int) ((0.004f + 0.06f * size * g.uniform()) * sr);
            if (pos < len) { L[(size_t) pos] += 0.4f * g.bipolar(); R[(size_t) (std::min (len - 1, pos + (int) (g.uniform() * 0.002f * sr)))] += 0.4f * g.bipolar(); }
        }
        if (conv.loadIR (L.data(), R.data(), len)) irDirty.store (false);
    }
    /** Loads a user impulse response (message thread, already resampled to the current sample rate). */
    void loadUserIR (const float* L, const float* R, int len) { const std::lock_guard<std::mutex> lock (irMutex); if (conv.loadIR (L, R, len)) userIR = true; }
    void clearUserIR() { userIR = false; irDirty.store (true); }
    bool hasUserIR() const noexcept { return userIR; }

private:
    static void hadamard (float* x) noexcept
    {
        for (int h = 1; h < kLines; h <<= 1)
            for (int i = 0; i < kLines; i += h << 1)
                for (int j = i; j < i + h; ++j) { const float a = x[j], b = x[j + h]; x[j] = a + b; x[j + h] = a - b; }
        const float s = 1.0f / std::sqrt ((float) kLines);
        for (int k = 0; k < kLines; ++k) x[k] *= s;
    }
    std::array<dsp::DelayLine, kLines> lines;
    std::array<dsp::OnePole, kLines> damp;
    dsp::DelayLine preL, preR;
    PartitionedConvolver conv;
    std::atomic<float> irSize { -1 }, irDecay { -1 }, irDamp { -1 };
    std::atomic<bool> irDirty { false };   // set by process() only when Convolution mode needs a (new) IR
    std::atomic<bool> userIR { false };
    std::mutex irMutex;
    double modPh = 0;
    Rng rng;
};

//==============================================================================
/** Physically based moving source: the propagation delay d/c changes with distance → true Doppler shift,
    1/r attenuation, distance-dependent air absorption and azimuth panning. */
class DopplerMotion final : public Effect
{
public:
    using Effect::Effect;
    static constexpr float kSpeedOfSound = 343.0f;
    void prepare (double sampleRate, int) override
    {
        sr = sampleRate; dl.prepare ((int) (0.45 * sampleRate)); dr.prepare ((int) (0.45 * sampleRate));
        airL.prepare (sampleRate); airR.prepare (sampleRate); reset();
    }
    void reset() override { dl.reset(); dr.reset(); t = 0; prevDelay = -1; airL.reset(); airR.reset(); }

    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext& ctx) noexcept override
    {
        const int traj = PI (ps, 0);
        const float v = P (ps, 1), dist = P (ps, 2), shift = P (ps, 3), width = P (ps, 4), air = P (ps, 5);
        const float dt = (float) n / (float) sr;
        float x = 0, y = dist;
        const float L = std::max (20.0f, dist * 8.0f);
        switch (traj)
        {
            case 0: { const float period = 2.0f * L / v; t = std::fmod (t + dt, period); x = -L + v * t; y = dist; break; }
            case 1: { const float w = v / std::max (1.0f, dist); t = std::fmod (t + dt * w, kTwoPi); x = dist * std::cos (t); y = dist * std::sin (t); break; }
            case 2: { const float period = (100.0f - dist) / v + 0.5f; t = std::fmod (t + dt, period); y = std::max (dist, 100.0f - v * t); break; }
            case 3: { const float period = (100.0f - dist) / v + 0.5f; t = std::fmod (t + dt, period); y = std::min (100.0f, dist + v * t); break; }
            default:
                if (ctx.motion) { const float R = dist * 4.0f; x = ctx.motion->x * R; y = dist + (1.0f - ctx.motion->y) * 0.5f * R; }
                break;
        }
        const float d = std::sqrt (x * x + y * y);
        const float baseDelay = dist / kSpeedOfSound;
        const float delaySec = baseDelay + (d / kSpeedOfSound - baseDelay) * shift;
        const float target = clamp (delaySec * (float) sr, 2.0f, (float) dl.capacity() - 4.0f);
        if (prevDelay < 0) prevDelay = target;
        const float gain = clamp (dist / std::max (0.5f, d), 0.0f, 1.5f);
        const float cut = std::min ((float) sr * 0.45f, 20000.0f / (1.0f + air * d / 8.0f));
        airL.setCutoff (cut); airR.setCutoff (cut);
        const float az = clamp (x / std::max (1.0f, d), -1.0f, 1.0f) * width;
        float gl, gr; panGains (az, gl, gr);
        for (int i = 0; i < n; ++i)
        {
            const float del = prevDelay + (target - prevDelay) * (float) (i + 1) / (float) n;
            dl.push (l[i]); dr.push (r[i]);
            const float a = airL.lowpass (dl.read (del)) * gain, b = airR.lowpass (dr.read (del)) * gain;
            const float m = 0.5f * (a + b);
            l[i] = m * gl * 1.414f * width + a * (1.0f - width);
            r[i] = m * gr * 1.414f * width + b * (1.0f - width);
        }
        prevDelay = target;
    }
private:
    dsp::DelayLine dl, dr;
    dsp::OnePole airL, airR;
    float t = 0, prevDelay = -1;
};

//==============================================================================
/** Stereo position, width (M/S), movement (auto-pan), distance (level, air, early reflection, narrowing),
    optionally following the Motion Designer trajectory. */
class SpatialMotion final : public Effect
{
public:
    using Effect::Effect;
    void prepare (double sampleRate, int) override { sr = sampleRate; er.prepare ((int) (0.05 * sampleRate)); lpL.prepare (sampleRate); lpR.prepare (sampleRate); reset(); }
    void reset() override { er.reset(); ph = 0; lpL.reset(); lpR.reset(); }
    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext& ctx) noexcept override
    {
        const float pos = P (ps, 0), width = P (ps, 1), movement = P (ps, 2), rate = P (ps, 3), distance = P (ps, 4);
        const bool follow = PI (ps, 5) == 1 && ctx.motion != nullptr;
        ph += rate * n / sr; ph -= std::floor (ph);
        float pan = pos + movement * std::sin (kTwoPi * (float) ph);
        float d = distance;
        if (follow) { pan = ctx.motion->x; d = clamp (distance + (1.0f - (ctx.motion->y + 1.0f) * 0.5f) * 0.8f, 0.0f, 1.0f); }
        pan = clamp (pan, -1.0f, 1.0f);
        float gl, gr; panGains (pan, gl, gr);
        const float w = width * (1.0f - 0.7f * d);
        const float att = 1.0f - 0.6f * d;
        const float cut = 20000.0f * std::pow (0.15f, d);
        lpL.setCutoff (cut); lpR.setCutoff (cut);
        const float erDelay = (0.008f + 0.017f * d) * (float) sr;
        for (int i = 0; i < n; ++i)
        {
            float mid = 0.5f * (l[i] + r[i]), side = 0.5f * (l[i] - r[i]) * w;
            float a = (mid + side), b = (mid - side);
            er.push (mid);
            const float refl = er.read (erDelay) * 0.35f * d;
            a = lpL.lowpass (a) * att + refl; b = lpR.lowpass (b) * att + refl;
            l[i] = a * gl * 1.414f; r[i] = b * gr * 1.414f;
        }
    }
private:
    dsp::DelayLine er;
    dsp::OnePole lpL, lpR;
    double ph = 0;
};
} // namespace natura
