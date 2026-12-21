// NATURA — Procedural Nature Synthesis & Cinematic Sound Design
// (c) fiftyONE3. Core utilities. Platform independent, no JUCE dependency.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

namespace natura
{
inline constexpr float kPi     = 3.14159265358979323846f;
inline constexpr float kTwoPi  = 6.28318530717958647692f;
inline constexpr float kHalfPi = 1.57079632679489661923f;
inline constexpr int   kControlBlock = 32;   // control-rate sub block (samples)
inline constexpr int   kNumSources   = 8;
inline constexpr int   kNumPhys      = 10;
inline constexpr int   kVoicesPerModule = 32; // initial polyphony per generator module
inline constexpr int   kNumEffects   = 12;
inline constexpr int   kMatrixSlots  = 16;
inline constexpr int   kSeqSteps     = 16;
inline constexpr int   kMotionPoints = 16;

template <typename T> constexpr T clamp (T v, T lo, T hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }
template <typename T> constexpr T lerp (T a, T b, T t) noexcept { return a + (b - a) * t; }

inline float flushDenormal (float v) noexcept { return std::abs (v) < 1.0e-15f ? 0.0f : v; }
inline float dbToGain (float db) noexcept { return db <= -96.0f ? 0.0f : std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept  { return g <= 1.0e-5f ? -100.0f : 20.0f * std::log10 (g); }
inline float midiToHz (float note) noexcept { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }
inline float semitonesToRatio (float st) noexcept { return std::exp2 (st / 12.0f); }

/** Pade-style tanh approximation, accurate to ~1e-3 in [-3,3] and saturating beyond. */
inline float fastTanh (float x) noexcept
{
    x = clamp (x, -4.5f, 4.5f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/** Fast sine for x in any range (wraps), max error ~1e-3. Used in dense bubble/grain banks. */
inline float fastSin (float x) noexcept
{
    x = x - kTwoPi * std::floor ((x + kPi) / kTwoPi);    // wrap to [-pi, pi)
    const float y = (4.0f / kPi) * x - (4.0f / (kPi * kPi)) * x * std::abs (x);
    return 0.225f * (y * std::abs (y) - y) + y;
}

/** Equal-power pan, pan in [-1, 1]. */
inline void panGains (float pan, float& l, float& r) noexcept
{
    const float a = (clamp (pan, -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
    l = std::cos (a);
    r = std::sin (a);
}

/** Small, fast, deterministic RNG (xorshift128+ style, 32-bit output). Real-time safe. */
class Rng
{
public:
    explicit Rng (uint32_t seed = 0x9E3779B9u) noexcept { setSeed (seed); }
    void setSeed (uint32_t seed) noexcept
    {
        s0 = seed ? seed : 0xA341316Cu;
        s1 = (seed * 0x6C078965u) ^ 0xC8013EA4u;
        for (int i = 0; i < 4; ++i) next();
    }
    uint32_t next() noexcept
    {
        uint32_t x = s0; const uint32_t y = s1;
        s0 = y; x ^= x << 23; x ^= x >> 17; x ^= y ^ (y >> 26);
        s1 = x;
        return s0 + s1;
    }
    float uniform() noexcept { return (float) (next() >> 8) * (1.0f / 16777216.0f); }    // [0,1)
    float bipolar() noexcept { return uniform() * 2.0f - 1.0f; }                           // [-1,1)
    float range (float lo, float hi) noexcept { return lo + (hi - lo) * uniform(); }
    int   integer (int n) noexcept { return n <= 1 ? 0 : (int) (next() % (uint32_t) n); }
    bool  chance (float p) noexcept { return uniform() < p; }
    /** Approximate gaussian (sum of 4 uniforms), unit variance. */
    float gaussian() noexcept { return (uniform() + uniform() + uniform() + uniform() - 2.0f) * 1.7320508f; }
    /** Exponential inter-arrival time for a Poisson process with given rate (events/s). */
    float poissonInterval (float rate) noexcept
    {
        if (rate <= 1.0e-6f) return 1.0e9f;
        return -std::log (std::max (1.0e-7f, 1.0f - uniform())) / rate;
    }
private:
    uint32_t s0 = 1, s1 = 2;
};

/** One-pole parameter smoother (click-free parameter changes). */
class Smoother
{
public:
    void prepare (double sampleRate, float timeMs) noexcept
    {
        const float t = std::max (0.01f, timeMs) * 0.001f;
        coeff = 1.0f - std::exp (-1.0f / (t * (float) sampleRate));
    }
    void reset (float v) noexcept { current = target = v; }
    void setTarget (float v) noexcept { target = v; }
    float next() noexcept { current += (target - current) * coeff; return current; }
    /** Advance n samples at once (control rate use). */
    float advance (int n) noexcept
    {
        const float k = 1.0f - std::pow (1.0f - coeff, (float) n);
        current += (target - current) * k;
        return current;
    }
    float value() const noexcept { return current; }
private:
    float current = 0.0f, target = 0.0f, coeff = 1.0f;
};

/** Smoothed random walk / 1/f-ish modulator used for organic micro variation. */
class RandomWalk
{
public:
    void prepare (double sr) noexcept { sampleRate = (float) sr; }
    void setRate (float hz) noexcept { rate = std::max (0.001f, hz); }
    void seed (uint32_t s) noexcept { rng.setSeed (s); }
    /** Advance n samples; returns value in [-1,1]. */
    float advance (int n) noexcept
    {
        phase += rate * (float) n / sampleRate;
        while (phase >= 1.0f) { phase -= 1.0f; from = to; to = rng.bipolar(); }
        const float t = phase * phase * (3.0f - 2.0f * phase);
        return from + (to - from) * t;
    }
private:
    Rng rng;
    float sampleRate = 48000.0f, rate = 1.0f, phase = 0.0f, from = 0.0f, to = 0.0f;
};

/** Host transport snapshot passed to the engine each block. */
struct TransportInfo
{
    double bpm = 120.0;
    double ppqAtBlockStart = 0.0;
    bool   isPlaying = false;
    bool   hasPpq = false;
    int    timeSigNumerator = 4;
    int    timeSigDenominator = 4;
};

/** Platform-neutral MIDI message used by the core engine. */
struct MidiEvent
{
    enum class Type : uint8_t { NoteOn, NoteOff, Controller, PitchBend, ChannelPressure, PolyPressure, AllNotesOff };
    Type    type = Type::NoteOn;
    uint8_t channel = 1;     // 1..16
    uint8_t number = 0;      // note or CC
    float   value = 0.0f;    // velocity / CC / pressure in [0,1]; pitch bend in [-1,1]
    int     sampleOffset = 0;
};

/** Tempo-sync divisions (in quarter notes). Shared by LFO, Arp, Sequencer, Glitch. */
inline constexpr std::array<double, 16> kSyncDivisionBeats { 8.0, 4.0, 2.0, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0,
                                                               0.375, 0.25, 1.0 / 6.0, 0.1875, 0.125, 1.0 / 12.0, 0.0625, 0.03125 };
inline const char* const kSyncDivisionNames[16] { "2 bars", "1 bar", "1/2", "1/4", "1/4T", "1/8D", "1/8", "1/8T",
                                                   "1/16D", "1/16", "1/16T", "1/32D", "1/32", "1/32T", "1/64", "1/128" };
inline double divisionToHz (int division, double bpm) noexcept
{
    const double beats = kSyncDivisionBeats[(size_t) clamp (division, 0, 15)];
    return (bpm / 60.0) / beats;
}
} // namespace natura
