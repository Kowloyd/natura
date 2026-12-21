// NATURA — self-contained radix-2 FFT and a streaming STFT processor (no external dependencies).
#pragma once
#include "../Core/Common.h"
#include <complex>
#include <functional>

namespace natura::dsp
{
class FFT
{
public:
    using cfloat = std::complex<float>;
    void prepare (int order)
    {
        n = 1 << order;
        twiddle.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i) twiddle[(size_t) i] = std::polar (1.0f, -kTwoPi * (float) i / (float) n);
        bitrev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0; for (int b = 0; b < order; ++b) if (i & (1 << b)) r |= 1 << (order - 1 - b);
            bitrev[(size_t) i] = r;
        }
    }
    int size() const noexcept { return n; }

    /** In-place complex FFT. inverse=true computes the unscaled inverse. */
    void perform (cfloat* data, bool inverse) const noexcept
    {
        for (int i = 0; i < n; ++i) { const int j = bitrev[(size_t) i]; if (j > i) std::swap (data[i], data[j]); }
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len >> 1, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < half; ++k)
                {
                    cfloat w = twiddle[(size_t) (k * step)];
                    if (inverse) w = std::conj (w);
                    const cfloat t = w * data[i + k + half];
                    data[i + k + half] = data[i + k] - t;
                    data[i + k] += t;
                }
        }
    }
private:
    int n = 0;
    std::vector<cfloat> twiddle;
    std::vector<int> bitrev;
};

/** Streaming STFT with Hann analysis/synthesis windows, 75% overlap, sample-by-sample IO.
    Latency = fftSize samples. The spectral callback operates on bins [0, fftSize/2]. */
class STFT
{
public:
    using cfloat = std::complex<float>;
    void prepare (int order)
    {
        fft.prepare (order);
        N = fft.size(); hop = N / 4;
        window.resize ((size_t) N);
        for (int i = 0; i < N; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);
        inBuf.assign ((size_t) N, 0.0f); outBuf.assign ((size_t) N * 2, 0.0f); frame.assign ((size_t) N, {});
        // Hann^2 at 75% overlap sums to 1.5
        norm = 1.0f / (1.5f * (float) N);
        inPos = 0; hopCount = 0; outRead = 0;
    }
    void reset() { std::fill (inBuf.begin(), inBuf.end(), 0.0f); std::fill (outBuf.begin(), outBuf.end(), 0.0f); inPos = hopCount = outRead = 0; }
    int fftSize() const noexcept { return N; }
    int hopSize() const noexcept { return hop; }

    template <typename SpectralFn>
    float process (float x, SpectralFn&& fn) noexcept
    {
        inBuf[(size_t) inPos] = x;
        inPos = (inPos + 1) % N;
        const float y = outBuf[(size_t) outRead];
        outBuf[(size_t) outRead] = 0.0f;
        outRead = (outRead + 1) % (N * 2);
        if (++hopCount >= hop)
        {
            hopCount = 0;
            for (int i = 0; i < N; ++i) frame[(size_t) i] = cfloat (inBuf[(size_t) ((inPos + i) % N)] * window[(size_t) i], 0.0f);
            fft.perform (frame.data(), false);
            fn (frame.data(), N / 2 + 1);
            for (int k = 1; k < N / 2; ++k) frame[(size_t) (N - k)] = std::conj (frame[(size_t) k]);   // keep hermitian
            frame[0] = cfloat (frame[0].real(), 0.0f); frame[(size_t) N / 2] = cfloat (frame[(size_t) N / 2].real(), 0.0f);
            fft.perform (frame.data(), true);
            for (int i = 0; i < N; ++i)
                outBuf[(size_t) ((outRead + i) % (N * 2))] += frame[(size_t) i].real() * window[(size_t) i] * norm;
        }
        return y;
    }
private:
    FFT fft;
    int N = 0, hop = 0, inPos = 0, hopCount = 0, outRead = 0;
    float norm = 1.0f;
    std::vector<float> window, inBuf, outBuf;
    std::vector<cfloat> frame;
};
} // namespace natura::dsp
