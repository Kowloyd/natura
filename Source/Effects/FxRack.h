// NATURA — Cinematic master effects rack: 12 effects, reorderable, serial or parallel routing,
// per-effect ON (click-free fade), MIX and LEVEL, dry-path latency alignment for spectral effects.
#pragma once
#include "SpectralEffects.h"
#include "TimeEffects.h"
#include "ToneEffects.h"
#include "SpaceEffects.h"
#include <memory>

namespace natura
{
class FxRack
{
public:
    enum Id { SMorph = 0, Granular, TimeWarpId, ResonatorId, Glitch, FreqShift, Space, Doppler, Pitch, SDist, Spatial, SubH };

    FxRack()
    {
        fx[SMorph]     = std::make_unique<SpectralMorph> (SMorph);
        fx[Granular]   = std::make_unique<GranularFreeze> (Granular);
        fx[TimeWarpId] = std::make_unique<TimeWarp> (TimeWarpId);
        fx[ResonatorId]= std::make_unique<Resonator> (ResonatorId);
        fx[Glitch]     = std::make_unique<GlitchStutter> (Glitch);
        fx[FreqShift]  = std::make_unique<FrequencyShifter> (FreqShift);
        fx[Space]      = std::make_unique<SpaceReverb> (Space);
        fx[Doppler]    = std::make_unique<DopplerMotion> (Doppler);
        fx[Pitch]      = std::make_unique<PitchDimension> (Pitch);
        fx[SDist]      = std::make_unique<SpectralDistortion> (SDist);
        fx[Spatial]    = std::make_unique<SpatialMotion> (Spatial);
        fx[SubH]       = std::make_unique<SubHarmonic> (SubH);
        // default musical order: pitch/spectral → time → tone → space/motion
        const int def[kNumEffects] { Pitch, FreqShift, SMorph, SDist, Granular, TimeWarpId, Glitch, ResonatorId, SubH, Doppler, Spatial, Space };
        for (int i = 0; i < kNumEffects; ++i) order[(size_t) i].store (def[i]);
    }

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (int e = 0; e < kNumEffects; ++e)
        {
            fx[(size_t) e]->prepare (sampleRate, maxBlock);
            const int lat = fx[(size_t) e]->latencySamples();
            dryDelayL[(size_t) e].prepare (std::max (8, lat + 8)); dryDelayR[(size_t) e].prepare (std::max (8, lat + 8));
            act[(size_t) e].prepare (sampleRate, 12.0f); act[(size_t) e].reset (0.0f);
            mixS[(size_t) e].prepare (sampleRate, 20.0f); lvlS[(size_t) e].prepare (sampleRate, 20.0f);
        }
        for (auto* b : { &inL, &inR, &wl, &wr, &accL, &accR }) b->assign ((size_t) std::max (kControlBlock, maxBlock), 0.0f);
    }

    void reset() { for (auto& f : fx) f->reset(); }

    /** Message thread: set processing order (permutation of 0..11). */
    void setOrder (const int* newOrder) noexcept { for (int i = 0; i < kNumEffects; ++i) order[(size_t) i].store (clamp (newOrder[i], 0, kNumEffects - 1)); }
    int orderAt (int slot) const noexcept { return order[(size_t) slot].load(); }
    SpaceReverb& space() noexcept { return *static_cast<SpaceReverb*> (fx[Space].get()); }

    void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext& ctx) noexcept
    {
        const bool parallel = ps.getInt (pid::global (pid::FxRouting)) == 1;
        // read a consistent permutation (fall back to identity if a concurrent edit produced duplicates)
        int ord[kNumEffects]; bool seen[kNumEffects] {}; bool valid = true;
        for (int i = 0; i < kNumEffects; ++i) { ord[i] = order[(size_t) i].load (std::memory_order_relaxed); if (seen[ord[i]]) valid = false; seen[ord[i]] = true; }
        if (! valid) for (int i = 0; i < kNumEffects; ++i) ord[i] = i;

        if (parallel)
        {
            std::copy (l, l + n, inL.begin()); std::copy (r, r + n, inR.begin());
            std::copy (l, l + n, accL.begin()); std::copy (r, r + n, accR.begin());
        }
        for (int s = 0; s < kNumEffects; ++s)
        {
            const int e = ord[s];
            auto& a = act[(size_t) e];
            a.setTarget (ps.getBool (pid::fx (e, pid::FxOn)) ? 1.0f : 0.0f);
            if (a.value() < 1.0e-4f && ! ps.getBool (pid::fx (e, pid::FxOn))) { a.reset (0.0f); feedDry (e, parallel ? inL.data() : l, parallel ? inR.data() : r, n); continue; }
            mixS[(size_t) e].setTarget (ps.get (pid::fx (e, pid::FxMix)));
            lvlS[(size_t) e].setTarget (dbToGain (ps.get (pid::fx (e, pid::FxLevel))));
            const float* srcL = parallel ? inL.data() : l;
            const float* srcR = parallel ? inR.data() : r;
            std::copy (srcL, srcL + n, wl.begin()); std::copy (srcR, srcR + n, wr.begin());
            FxContext c = ctx;
            if (e != Space) { c.auxL = nullptr; c.auxR = nullptr; }
            fx[(size_t) e]->process (wl.data(), wr.data(), n, ps, c);
            const bool hasLatency = fx[(size_t) e]->latencySamples() > 0;
            const int lat = fx[(size_t) e]->latencySamples();
            for (int i = 0; i < n; ++i)
            {
                const float av = a.next(), m = mixS[(size_t) e].next(), g = lvlS[(size_t) e].next();
                float dl = srcL[i], dr = srcR[i];
                dryDelayL[(size_t) e].push (dl); dryDelayR[(size_t) e].push (dr);
                if (hasLatency) { dl = dryDelayL[(size_t) e].readInt (lat); dr = dryDelayR[(size_t) e].readInt (lat); }
                const float yl = g * (dl * (1.0f - m) + wl[(size_t) i] * m);
                const float yr = g * (dr * (1.0f - m) + wr[(size_t) i] * m);
                if (parallel) { accL[(size_t) i] += av * (yl - srcL[i]); accR[(size_t) i] += av * (yr - srcR[i]); }
                else { l[i] = srcL[i] + av * (yl - srcL[i]); r[i] = srcR[i] + av * (yr - srcR[i]); }
            }
        }
        if (parallel) { std::copy (accL.begin(), accL.begin() + n, l); std::copy (accR.begin(), accR.begin() + n, r); }
    }

private:
    void feedDry (int e, const float* l, const float* r, int n) noexcept
    {   // keep the latency-alignment line current so switching on is seamless
        for (int i = 0; i < n; ++i) { dryDelayL[(size_t) e].push (l[i]); dryDelayR[(size_t) e].push (r[i]); }
    }
    double sr = 48000.0;
    std::array<std::unique_ptr<Effect>, kNumEffects> fx;
    std::array<std::atomic<int>, kNumEffects> order {};
    std::array<dsp::DelayLine, kNumEffects> dryDelayL, dryDelayR;
    std::array<Smoother, kNumEffects> act, mixS, lvlS;
    std::vector<float> inL, inR, wl, wr, accL, accR;
};
} // namespace natura
