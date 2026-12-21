// NATURA — SUB OSC, NOISE GENERATOR and SAMPLE (hybrid) modules.
#pragma once
#include "SourceModule.h"
#include "../DSP/NoiseColours.h"
#include "../DSP/Oscillators.h"

namespace natura
{
//==============================================================================
/** Generic small voice allocator for the auxiliary modules. */
template <typename VoiceT, int N>
struct VoicePool
{
    std::array<VoiceT, N> v;
    uint64_t age = 0;
    VoiceT* allocate() noexcept
    {
        for (auto& x : v) if (! x.env.isActive()) { x.age = ++age; return &x; }
        VoiceT* best = nullptr; uint64_t oldest = UINT64_MAX;
        for (auto& x : v) if (x.age < oldest) { oldest = x.age; best = &x; }
        if (best) best->age = ++age;
        return best;
    }
};

//==============================================================================
class SubOscModule
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (auto& v : pool.v) { v.osc.prepare (sampleRate); v.env.prepare (sampleRate); v.env.reset(); }
        lfo.prepare (sampleRate, 0x5B05u);
    }
    void noteOn (int note, float vel, int ch) noexcept
    {
        if (auto* v = pool.allocate()) { v->note = note; v->ch = ch; v->vel = vel; v->held = true; v->osc.reset(); v->env.noteOn(); }
    }
    void noteOff (int note, int ch, bool sustain) noexcept
    {
        for (auto& v : pool.v) if (v.env.isActive() && v.held && v.note == note && v.ch == ch) { if (sustain) v.sustained = true; else { v.held = false; v.env.noteOff(); } }
    }
    void sustainUp() noexcept { for (auto& v : pool.v) if (v.sustained) { v.sustained = false; v.held = false; v.env.noteOff(); } }
    void allNotesOff() noexcept { for (auto& v : pool.v) { v.held = false; v.env.noteOff(); } }

    void render (float* l, float* r, int n, const ParamSnapshot& ps, const TransportInfo& t, const ExpressionState& ex) noexcept
    {
        using namespace pid;
        LFO::Settings ls; ls.shape = ps.getInt (sub (SubLfoShape)); ls.rateHz = ps.get (sub (SubLfoRate)); ls.depth = ps.get (sub (SubLfoDepth));
        const float lv = lfo.advance (n, ls, t);
        const int dest = ps.getInt (sub (SubLfoDest));
        const bool on = ps.getBool (sub (SubOn));
        const int wave = ps.getInt (sub (SubWave));
        const int oct = ps.getInt (sub (SubOctave)) + 1;
        const float tune = ps.get (sub (SubTune)) + (dest == 0 ? lv * 2.0f : 0.0f);
        const float level = ps.get (sub (SubLevel)) * (dest == 1 ? 1.0f + 0.5f * (lv - ls.depth) : 1.0f);
        const float drive = clamp (ps.get (sub (SubDrive)) + (dest == 2 ? lv * 0.5f : 0.0f), 0.0f, 1.0f);
        float gl, gr; panGains (ps.get (sub (SubPan)), gl, gr);
        const float driveGain = 1.0f + drive * 9.0f, comp = 1.0f / fastTanh (driveGain);
        float envMax = 0.0f;
        for (auto& v : pool.v)
        {
            if (! v.env.isActive()) continue;
            v.env.set (ps.get (sub (SubAttack)), ps.get (sub (SubDecay)), ps.get (sub (SubSustain)), ps.get (sub (SubRelease)));
            v.osc.setFrequency (midiToHz ((float) (v.note - 12 * oct) + tune + ex.bendFor (v.ch)));
            const float g = level * (0.3f + 0.7f * v.vel);
            for (int i = 0; i < n; ++i)
            {
                float s = v.osc.process (wave);
                s = drive > 0.001f ? fastTanh (s * driveGain) * comp : s;
                s *= v.env.process() * g;
                if (on) { l[i] += s * gl; r[i] += s * gr; }
            }
            envMax = std::max (envMax, v.env.value());
        }
        envValue = envMax;
    }
    float envValue = 0.0f;
private:
    struct V { dsp::BlepOscillator osc; ADSR env; int note = 60, ch = 1; float vel = 1; bool held = false, sustained = false; uint64_t age = 0; };
    VoicePool<V, 16> pool;
    LFO lfo;
    float sr = 48000.0f;
};

//==============================================================================
class NoiseModule
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        uint32_t s = 0x4E01u;
        for (auto& v : pool.v)
        {
            v.nA.prepare (sampleRate, s++); v.nB.prepare (sampleRate, s++ * 7u);
            for (auto* f : { &v.fL, &v.fR, &v.hL, &v.hR, &v.air, &v.fric, &v.feath, &v.wind, &v.org }) f->prepare (sampleRate);
            v.hL.setMode (dsp::SVF::Mode::HighPass); v.hR.setMode (dsp::SVF::Mode::HighPass);
            v.air.setMode (dsp::SVF::Mode::HighPass);
            for (auto* f : { &v.fric, &v.feath, &v.wind, &v.org }) f->setMode (dsp::SVF::Mode::BandPass);
            v.walk.prepare (sampleRate); v.walk.seed (s * 13u);
            v.gust.prepare (sampleRate); v.gust.seed (s * 17u); v.gust.setRate (0.35f);
            v.orgWalk.prepare (sampleRate); v.orgWalk.seed (s * 19u); v.orgWalk.setRate (0.6f);
            v.shimmer.prepare (sampleRate); v.shimmer.seed (s * 23u); v.shimmer.setRate (9.0f);
            v.rng.setSeed (s * 29u);
            v.env.prepare (sampleRate); v.env.reset();
        }
        lfo.prepare (sampleRate, 0x4E1Fu);
        follower.prepare (sampleRate, 5.0f, 120.0f);
    }
    void noteOn (int note, float vel, int ch) noexcept { if (auto* v = pool.allocate()) { v->note = note; v->ch = ch; v->vel = vel; v->held = true; v->env.noteOn(); } }
    void noteOff (int note, int ch, bool sustain) noexcept
    {
        for (auto& v : pool.v) if (v.env.isActive() && v.held && v.note == note && v.ch == ch) { if (sustain) v.sustained = true; else { v.held = false; v.env.noteOff(); } }
    }
    void sustainUp() noexcept { for (auto& v : pool.v) if (v.sustained) { v.sustained = false; v.held = false; v.env.noteOff(); } }
    void allNotesOff() noexcept { for (auto& v : pool.v) { v.held = false; v.env.noteOff(); } }

    void render (float* l, float* r, int n, const ParamSnapshot& ps, const TransportInfo& t) noexcept
    {
        using namespace pid;
        LFO::Settings ls; ls.shape = ps.getInt (noise (NzLfoShape)); ls.rateHz = ps.get (noise (NzLfoRate)); ls.depth = ps.get (noise (NzLfoDepth));
        const float lv = lfo.advance (n, ls, t);
        const int dest = ps.getInt (noise (NzLfoDest));
        const bool on = ps.getBool (noise (NzOn));
        const int type = ps.getInt (noise (NzType));
        const int ftype = ps.getInt (noise (NzFilterType));
        const float baseFreq = ps.get (noise (NzFrequency)) * (dest == 0 ? std::exp2 (lv * 3.0f) : 1.0f);
        const float res = ps.get (noise (NzResonance));
        const float modAmt = ps.get (noise (NzModAmount)), modRate = ps.get (noise (NzModRate));
        const float level = ps.get (noise (NzLevel)) * (dest == 1 ? 1.0f + 0.5f * (lv - ls.depth) : 1.0f);
        const float width = clamp (ps.get (noise (NzWidth)) + (dest == 3 ? lv : 0.0f), 0.0f, 1.0f);
        float gl, gr; panGains (ps.get (noise (NzPan)) + (dest == 2 ? lv : 0.0f), gl, gr);
        const float hpf = ps.get (noise (NzHpfCutoff)), hpfRes = ps.get (noise (NzHpfRes));
        const float cAir = ps.get (noise (NzAir)), cFric = ps.get (noise (NzFriction)), cFeath = ps.get (noise (NzFeather));
        const float cWind = ps.get (noise (NzWind)), cOrg = ps.get (noise (NzOrganic));
        const auto mode = ftype == 0 ? dsp::SVF::Mode::LowPass : ftype == 1 ? dsp::SVF::Mode::BandPass : dsp::SVF::Mode::HighPass;
        float envMax = 0.0f;
        float mono[kControlBlock] {};

        for (auto& v : pool.v)
        {
            if (! v.env.isActive()) continue;
            v.env.set (ps.get (noise (NzAttack)), ps.get (noise (NzDecay)), ps.get (noise (NzSustain)), ps.get (noise (NzRelease)));
            v.walk.setRate (modRate);
            const float fc = clamp (baseFreq * std::exp2 (v.walk.advance (n) * 2.0f * modAmt), 20.0f, sr * 0.45f);
            v.fL.setMode (mode); v.fR.setMode (mode);
            v.fL.set (fc, res); v.fR.set (fc * 1.01f, res);
            v.hL.set (hpf, hpfRes); v.hR.set (hpf, hpfRes);
            v.air.set (std::min (sr * 0.45f, 6500.0f), 0.1f);
            v.fric.setQ (std::min (sr * 0.45f, 2200.0f), 1.2f);
            v.feath.setQ (std::min (sr * 0.45f, 4200.0f), 0.9f);
            const float g = 0.5f + 0.5f * v.gust.advance (n);
            v.wind.setQ (300.0f + 1300.0f * g, 2.0f);
            v.org.setQ (std::min (sr * 0.45f, 400.0f * std::exp2 (2.3f * (0.5f + 0.5f * v.orgWalk.advance (n)))), 4.0f);
            const float gain = level * (0.3f + 0.7f * v.vel);
            for (int i = 0; i < n; ++i)
            {
                const float a = v.nA.next (type), b = v.nB.next (type);
                const float inL = a, inR = a * (1.0f - width) + b * width;
                float sl = v.fL.process (inL), srr = v.fR.process (inR);
                if (ftype == 1) { sl *= 2.0f; srr *= 2.0f; }
                // character layers
                const float w = v.nA.white();
                float c = 0.0f;
                if (cAir > 0.0f)   c += v.air.process (w) * (0.8f + 0.4f * v.shimmer.advance (1)) * cAir * 0.5f;
                if (cFric > 0.0f)
                {
                    if (v.rng.uniform() < (40.0f + 160.0f * cFric) / sr) v.fricEnv = 1.0f;
                    v.fricEnv *= 0.9985f;
                    c += v.fric.processBandNorm (w) * v.fricEnv * cFric * 1.6f;
                }
                if (cFeath > 0.0f)
                {
                    v.featherPhase += (26.0f + 6.0f * v.shimmer.advance (0)) / sr; if (v.featherPhase >= 1.0f) v.featherPhase -= 1.0f;
                    const float am = 0.5f + 0.5f * std::sin (kTwoPi * v.featherPhase);
                    c += v.feath.processBandNorm (w) * am * am * cFeath * 1.4f;
                }
                if (cWind > 0.0f)  c += v.wind.processBandNorm (v.nB.pink() * 3.0f) * g * g * cWind * 1.6f;
                if (cOrg > 0.0f)   c += v.org.processBandNorm (v.nB.pink() * 3.0f) * cOrg * 1.6f;
                sl += c; srr += c;
                if (hpf > 21.0f) { sl = v.hL.process (sl); srr = v.hR.process (srr); }
                const float e = v.env.process() * gain;
                if (on) { l[i] += sl * e * gl; r[i] += srr * e * gr; }
                if (i < kControlBlock) mono[i] += sl * e;
            }
            envMax = std::max (envMax, v.env.value());
        }
        float followerLast = follower.value();
        for (int i = 0; i < std::min (n, kControlBlock); ++i) followerLast = follower.process (mono[i]);
        envValue = envMax;
        modValue = clamp (followerLast * 4.0f, 0.0f, 1.0f) * 2.0f - 1.0f;
    }
    float envValue = 0.0f, modValue = -1.0f;
private:
    struct V
    {
        dsp::ColouredNoise nA, nB;
        dsp::SVF fL, fR, hL, hR, air, fric, feath, wind, org;
        RandomWalk walk, gust, orgWalk, shimmer;
        Rng rng; ADSR env;
        int note = 60, ch = 1; float vel = 1, fricEnv = 0, featherPhase = 0; bool held = false, sustained = false; uint64_t age = 0;
    };
    VoicePool<V, 16> pool;
    LFO lfo;
    dsp::EnvelopeFollower follower;
    float sr = 48000.0f;
};

//==============================================================================
/** Audio sample data for the hybrid engine. Loaded on the message thread. */
struct SampleData
{
    std::vector<float> l, r;
    double sampleRate = 48000.0;
    int length() const noexcept { return (int) l.size(); }
};

/** Lock-free hand-over of sample data from the message thread to the audio thread (no deletion on audio thread). */
class SampleSlot
{
public:
    ~SampleSlot() { delete incoming.exchange (nullptr); delete retired.exchange (nullptr); delete active; }
    /** Message thread. Takes ownership. */
    void publish (SampleData* d) noexcept { delete incoming.exchange (d); }
    /** Message thread, periodically. */
    void collect() noexcept { delete retired.exchange (nullptr); }
    /** Audio thread, once per block. */
    const SampleData* acquire() noexcept
    {
        if (incoming.load (std::memory_order_acquire) != nullptr && retired.load (std::memory_order_acquire) == nullptr)
        {
            SampleData* d = incoming.exchange (nullptr);
            if (d != nullptr) { retired.store (active, std::memory_order_release); active = d; }
        }
        return active;
    }
private:
    std::atomic<SampleData*> incoming { nullptr }, retired { nullptr };
    SampleData* active = nullptr;
};

class SampleModule
{
public:
    void prepare (double sampleRate) { sr = sampleRate; for (auto& v : pool.v) { v.env.prepare (sampleRate); v.env.reset(); v.rng.setSeed ((uint32_t) (size_t) &v); } }
    void noteOn (int note, float vel, int ch) noexcept
    {
        if (auto* v = pool.allocate()) { v->note = note; v->ch = ch; v->vel = vel; v->held = true; v->needsStart = true; v->env.noteOn(); }
    }
    void noteOff (int note, int ch, bool sustain) noexcept
    {
        for (auto& v : pool.v) if (v.env.isActive() && v.held && v.note == note && v.ch == ch) { if (sustain) v.sustained = true; else { v.held = false; v.env.noteOff(); } }
    }
    void sustainUp() noexcept { for (auto& v : pool.v) if (v.sustained) { v.sustained = false; v.held = false; v.env.noteOff(); } }
    void allNotesOff() noexcept { for (auto& v : pool.v) { v.held = false; v.env.noteOff(); } }

    void render (float* l, float* r, int n, const ParamSnapshot& ps, const ExpressionState& ex, const SampleData* data) noexcept
    {
        using namespace pid;
        if (data == nullptr || data->length() < 2 || ! ps.getBool (sample (SmpOn))) { for (auto& v : pool.v) if (v.env.isActive()) v.env.reset(); return; }
        const int len = data->length();
        const bool granular = ps.getInt (sample (SmpMode)) == 1;
        const float level = ps.get (sample (SmpLevel));
        float gl, gr; panGains (ps.get (sample (SmpPan)), gl, gr);
        const float pitch = ps.get (sample (SmpPitch));
        const bool keytrack = ps.getBool (sample (SmpKeyTrack));
        const bool loop = ps.getBool (sample (SmpLoop));
        const double startPos = ps.get (sample (SmpStart)) * (len - 1);
        const float gpos = ps.get (sample (SmpGrainPos)), gsize = ps.get (sample (SmpGrainSize)) * 0.001f;
        const float gdens = ps.get (sample (SmpGrainDensity)), gspray = ps.get (sample (SmpGrainSpray));
        const double srRatio = data->sampleRate / sr;

        for (auto& v : pool.v)
        {
            if (! v.env.isActive()) continue;
            v.env.set (ps.get (sample (SmpAttack)), ps.get (sample (SmpDecay)), ps.get (sample (SmpSustain)), ps.get (sample (SmpRelease)));
            const double ratio = std::exp2 (((keytrack ? (double) (v.note - 60) : 0.0) + pitch + ex.bendFor (v.ch)) / 12.0) * srRatio;
            if (v.needsStart) { v.pos = startPos; v.needsStart = false; v.grainTimer = 0; for (auto& g : v.grains) g.on = false; }
            const float g = level * (0.3f + 0.7f * v.vel);
            for (int i = 0; i < n; ++i)
            {
                float a = 0.0f, b = 0.0f;
                if (! granular)
                {
                    if (v.pos >= len - 1) { if (loop) v.pos = startPos; else { v.env.reset(); break; } }
                    read (*data, v.pos, a, b);
                    v.pos += ratio;
                }
                else
                {
                    if (--v.grainTimer <= 0)
                    {
                        v.grainTimer = (int) (sr / std::max (1.0f, gdens) * v.rng.range (0.7f, 1.3f));
                        for (auto& gr2 : v.grains)
                            if (! gr2.on)
                            {
                                gr2.on = true;
                                gr2.len = std::max (32, (int) (gsize * sr));
                                gr2.t = 0;
                                gr2.pos = clamp ((double) (gpos + gspray * 0.25f * v.rng.bipolar()), 0.0, 1.0) * (len - 1);
                                gr2.inc = ratio;
                                gr2.pan = gspray * v.rng.bipolar();
                                break;
                            }
                    }
                    for (auto& gr2 : v.grains)
                    {
                        if (! gr2.on) continue;
                        const float w = 0.5f - 0.5f * std::cos (kTwoPi * (float) gr2.t / (float) gr2.len);
                        float x, y; read (*data, gr2.pos, x, y);
                        a += x * w * (1.0f - gr2.pan * 0.5f); b += y * w * (1.0f + gr2.pan * 0.5f);
                        gr2.pos += gr2.inc; if (gr2.pos >= len - 1) gr2.pos -= (len - 1);
                        if (++gr2.t >= gr2.len) gr2.on = false;
                    }
                    a *= 0.5f; b *= 0.5f;
                }
                const float e = v.env.process() * g;
                l[i] += a * e * gl; r[i] += b * e * gr;
            }
        }
    }
private:
    static void read (const SampleData& d, double pos, float& a, float& b) noexcept
    {
        const int i0 = clamp ((int) pos, 0, d.length() - 2); const float f = (float) (pos - i0);
        a = d.l[(size_t) i0] + f * (d.l[(size_t) i0 + 1] - d.l[(size_t) i0]);
        b = d.r[(size_t) i0] + f * (d.r[(size_t) i0 + 1] - d.r[(size_t) i0]);
    }
    struct Grain { bool on = false; int len = 0, t = 0; double pos = 0, inc = 1; float pan = 0; };
    struct V { ADSR env; Rng rng; std::array<Grain, 16> grains; double pos = 0; int note = 60, ch = 1, grainTimer = 0; float vel = 1; bool held = false, sustained = false, needsStart = false; uint64_t age = 0; };
    VoicePool<V, 16> pool;
    double sr = 48000.0;
};
} // namespace natura
