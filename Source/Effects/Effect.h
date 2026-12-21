// NATURA — effect interface for the cinematic master rack.
#pragma once
#include "../Core/Parameters.h"
#include "../Spatial/MotionDesigner.h"

namespace natura
{
struct FxContext
{
    TransportInfo transport;
    const MotionState* motion = nullptr;
    const float* auxL = nullptr;   // Space Send bus (only used by CONVOLUTION / SPACE)
    const float* auxR = nullptr;
};

class Effect
{
public:
    explicit Effect (int fxIndex) : index (fxIndex) {}
    virtual ~Effect() = default;
    virtual void prepare (double sampleRate, int maxBlock) = 0;
    virtual void reset() = 0;
    /** In-place: input → fully wet output. Mix / level / on-off are handled by the rack. */
    virtual void process (float* l, float* r, int n, const ParamSnapshot& ps, const FxContext& ctx) noexcept = 0;
    /** Wet-path latency (the rack delays the dry signal by the same amount when mixing). */
    virtual int latencySamples() const noexcept { return 0; }
    int fxIndex() const noexcept { return index; }
protected:
    float P (const ParamSnapshot& ps, int k) const noexcept { return ps.get (pid::fxParam (index, k)); }
    int   PI (const ParamSnapshot& ps, int k) const noexcept { return ps.getInt (pid::fxParam (index, k)); }
    const int index;
    double sr = 48000.0;
};
} // namespace natura
