// NATURA — Motion Designer: user-drawn closed trajectory (up to 16 points) played back free or locked to the DAW.
// Produces position (x, y), speed, direction and acceleration for Doppler / Spatial Motion and the mod matrix.
#pragma once
#include "../Core/Parameters.h"

namespace natura
{
/** Lock-free point storage: written on the message thread, read on the audio thread. */
class MotionPath
{
public:
    MotionPath()
    {   // default: a figure-of-eight fly-around
        for (int i = 0; i < 8; ++i)
        {
            const float a = kTwoPi * (float) i / 8.0f;
            xs[(size_t) i].store (0.85f * std::sin (a)); ys[(size_t) i].store (0.6f * std::sin (2.0f * a));
        }
        count.store (8);
    }
    void setPoints (const float* x, const float* y, int n) noexcept
    {
        n = clamp (n, 2, kMotionPoints);
        for (int i = 0; i < n; ++i) { xs[(size_t) i].store (clamp (x[i], -1.0f, 1.0f)); ys[(size_t) i].store (clamp (y[i], -1.0f, 1.0f)); }
        count.store (n);
    }
    int size() const noexcept { return count.load(); }
    float x (int i) const noexcept { return xs[(size_t) i].load (std::memory_order_relaxed); }
    float y (int i) const noexcept { return ys[(size_t) i].load (std::memory_order_relaxed); }
private:
    std::array<std::atomic<float>, kMotionPoints> xs {}, ys {};
    std::atomic<int> count { 0 };
};

struct MotionState { float x = 0, y = 0, speed = 0, direction = 0, acceleration = 0, t = 0; };

class MotionDesigner
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; t = 0; prevX = prevY = prevSpeed = 0; }

    const MotionState& process (int n, const ParamSnapshot& ps, const TransportInfo& tr, const MotionPath& path) noexcept
    {
        using namespace pid;
        const bool sync = ps.getBool (motion (MotSync));
        if (sync && tr.isPlaying && tr.hasPpq)
        {
            const double len = std::max (1.0f, ps.get (motion (MotLength)));
            t = std::fmod (tr.ppqAtBlockStart / len, 1.0); if (t < 0) t += 1.0;
        }
        else
        {
            const double secs = sync ? ps.get (motion (MotLength)) * 60.0 / std::max (20.0, tr.bpm) : (double) ps.get (motion (MotRate));
            t += (double) n / (sr * std::max (0.1, secs)); t -= std::floor (t);
        }
        const float smooth = ps.get (motion (MotSmooth));
        float x, y; positionAt ((float) t, smooth, path, x, y);
        const float dt = (float) n / (float) sr;
        const float vx = (x - prevX) / dt, vy = (y - prevY) / dt;
        const float sp = std::sqrt (vx * vx + vy * vy);
        state.x = x; state.y = y;
        state.speed = clamp (sp / 4.0f, 0.0f, 1.0f);
        if (sp > 1.0e-4f) state.direction = std::atan2 (vy, vx);
        state.acceleration = clamp ((sp - prevSpeed) / dt / 40.0f, -1.0f, 1.0f);
        state.t = (float) t;
        prevX = x; prevY = y; prevSpeed = sp;
        return state;
    }
    const MotionState& current() const noexcept { return state; }

    /** Catmull-Rom (smooth) ↔ linear interpolation on a closed path. Also used by the GUI. */
    static void positionAt (float t, float smooth, const MotionPath& path, float& x, float& y) noexcept
    {
        const int n = path.size();
        if (n < 2) { x = y = 0.0f; return; }
        const float f = t * (float) n;
        const int i1 = (int) f % n; const float u = f - std::floor (f);
        const int i0 = (i1 - 1 + n) % n, i2 = (i1 + 1) % n, i3 = (i1 + 2) % n;
        auto cr = [u] (float p0, float p1, float p2, float p3)
        {
            return 0.5f * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u * u + (-p0 + 3 * p1 - 3 * p2 + p3) * u * u * u);
        };
        const float lx = lerp (path.x (i1), path.x (i2), u), ly = lerp (path.y (i1), path.y (i2), u);
        const float cx = cr (path.x (i0), path.x (i1), path.x (i2), path.x (i3)), cy = cr (path.y (i0), path.y (i1), path.y (i2), path.y (i3));
        x = clamp (lerp (lx, cx, smooth), -1.0f, 1.0f); y = clamp (lerp (ly, cy, smooth), -1.0f, 1.0f);
    }

private:
    double sr = 48000.0, t = 0.0;
    float prevX = 0, prevY = 0, prevSpeed = 0;
    MotionState state;
};
} // namespace natura
