// NATURA — global modulation matrix: 16 slots, any source → any modulatable parameter,
// with depth, polarity and response-curve. Multiple slots may target the same destination (summed).
#pragma once
#include "../Core/Parameters.h"

namespace natura
{
class ModMatrix
{
public:
    static bool isUnipolarSource (int s) noexcept
    {
        return (s >= modsrc::SourceEnv0 && s < modsrc::NoiseGen)
            || s == modsrc::Velocity || s == modsrc::ModWheel || s == modsrc::Aftertouch || s == modsrc::MpePressure
            || s == modsrc::MpeTimbre || s == modsrc::SeqValue || s == modsrc::SeqGate || s == modsrc::MotionSpeed;
    }

    static float shape (float v, int curve) noexcept
    {
        const float a = std::abs (v), sg = v < 0.0f ? -1.0f : 1.0f;
        switch (curve)
        {
            case 1: return sg * a * a;                          // exponential
            case 2: return sg * std::sqrt (a);                  // logarithmic
            case 3: return sg * a * a * (3.0f - 2.0f * a);      // S-curve
            default: return v;
        }
    }

    /** sources: array of modsrc::Count values. ps effective values must already equal base values. */
    void apply (ParamSnapshot& ps, const float* sources) noexcept
    {
        const auto& reg = ParamRegistry::get();
        const auto& dests = reg.modDestinations();
        numActive = 0;
        for (int m = 0; m < kMatrixSlots; ++m)
        {
            slotValue[(size_t) m] = 0.0f;
            const int src = (int) std::lround (ps.getBase (pid::matrix (m, pid::MSource)));
            const int dst = (int) std::lround (ps.getBase (pid::matrix (m, pid::MDest)));
            const float amount = ps.getBase (pid::matrix (m, pid::MAmount));
            if (src <= 0 || src >= modsrc::Count || dst <= 0 || dst > (int) dests.size() || std::abs (amount) < 1.0e-4f) continue;
            float v = clamp (sources[src], -1.0f, 1.0f);
            const bool unipolarSrc = isUnipolarSource (src);
            const bool wantUnipolar = (int) std::lround (ps.getBase (pid::matrix (m, pid::MPolarity))) == 1;
            if (wantUnipolar && ! unipolarSrc) v = 0.5f * (v + 1.0f);
            else if (! wantUnipolar && unipolarSrc) v = 2.0f * v - 1.0f;
            v = shape (v, (int) std::lround (ps.getBase (pid::matrix (m, pid::MCurve))));
            const int target = dests[(size_t) (dst - 1)];
            int slot = -1;
            for (int k = 0; k < numActive; ++k) if (activeIdx[(size_t) k] == target) { slot = k; break; }
            if (slot < 0) { slot = numActive++; activeIdx[(size_t) slot] = target; activeOffset[(size_t) slot] = 0.0f; }
            activeOffset[(size_t) slot] += amount * v;
            slotValue[(size_t) m] = amount * v;
        }
        for (int k = 0; k < numActive; ++k)
        {
            const int idx = activeIdx[(size_t) k];
            const auto& d = reg.def (idx);
            const float norm = clamp (d.toNormalised (ps.getBase (idx)) + activeOffset[(size_t) k], 0.0f, 1.0f);
            ps.setEffective (idx, d.fromNormalised (norm));
        }
    }
    int activeDestinations() const noexcept { return numActive; }
    float slotOutput (int m) const noexcept { return slotValue[(size_t) m]; }

private:
    std::array<int, kMatrixSlots> activeIdx {};
    std::array<float, kMatrixSlots> activeOffset {}, slotValue {};
    int numActive = 0;
};
} // namespace natura
