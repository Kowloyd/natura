// NATURA — delay lines and circular buffers. Memory is allocated in prepare() only.
#pragma once
#include "../Core/Common.h"

namespace natura::dsp
{
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        size = 1; while (size < maxSamples + 4) size <<= 1;
        mask = size - 1;
        buffer.assign ((size_t) size, 0.0f);
        write = 0;
    }
    void reset() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); write = 0; }
    void push (float x) noexcept { buffer[(size_t) write] = x; write = (write + 1) & mask; }
    /** Delay in samples (>= 1), cubic Hermite interpolation. */
    float read (float delay) const noexcept
    {
        delay = clamp (delay, 1.0f, (float) (size - 4));
        const float rp = (float) write - delay;
        const int   i  = (int) std::floor (rp);
        const float f  = rp - (float) i;
        const float y0 = buffer[(size_t) ((i - 1) & mask)], y1 = buffer[(size_t) (i & mask)];
        const float y2 = buffer[(size_t) ((i + 1) & mask)], y3 = buffer[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    float readInt (int delay) const noexcept { return buffer[(size_t) ((write - clamp (delay, 1, size - 1)) & mask)]; }
    int capacity() const noexcept { return size - 4; }
private:
    std::vector<float> buffer;
    int size = 0, mask = 0, write = 0;
};

/** Stereo circular recording buffer with absolute-position interpolated reads (granular / stutter / warp). */
class RingBuffer
{
public:
    void prepare (int samples)
    {
        size = std::max (16, samples);
        l.assign ((size_t) size, 0.0f); r.assign ((size_t) size, 0.0f);
        writePos = 0;
    }
    void clear() noexcept { std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f); }
    void write (float a, float b) noexcept { l[(size_t) writePos] = a; r[(size_t) writePos] = b; if (++writePos >= size) writePos = 0; }
    int  position() const noexcept { return writePos; }
    int  length() const noexcept { return size; }
    /** pos is an absolute (wrapping) sample position. Linear interpolation. */
    void read (double pos, float& a, float& b) const noexcept
    {
        pos = std::fmod (pos, (double) size); if (pos < 0) pos += size;
        const int i0 = (int) pos; const int i1 = (i0 + 1) % size;
        const float f = (float) (pos - i0);
        a = l[(size_t) i0] + f * (l[(size_t) i1] - l[(size_t) i0]);
        b = r[(size_t) i0] + f * (r[(size_t) i1] - r[(size_t) i0]);
    }
private:
    std::vector<float> l, r;
    int size = 0, writePos = 0;
};
} // namespace natura::dsp
