#include "ReferenceAnalyzer.h"
#include "../DSP/FFT.h"
#include <cstdio>
#include <numeric>

namespace natura
{
AnalysisResult ReferenceAnalyzer::analyze (const float* x, int length, double sr)
{
    AnalysisResult r;
    if (x == nullptr || length < 2048 || sr <= 0) return r;
    r.durationSec = length / sr;

    constexpr int order = 11, N = 1 << order, hop = N / 4;
    dsp::FFT fft; fft.prepare (order);
    std::vector<std::complex<float>> buf ((size_t) N);
    std::vector<float> win ((size_t) N), mag ((size_t) N / 2 + 1), prevMag ((size_t) N / 2 + 1, 0.0f), avgMag ((size_t) N / 2 + 1, 0.0f);
    for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);

    std::vector<float> flux, frameRms;
    double centroidAcc = 0, flatAcc = 0, weightAcc = 0;
    const int frames = (length - N) / hop + 1;
    for (int f = 0; f < frames; ++f)
    {
        const int off = f * hop;
        double e = 0;
        for (int i = 0; i < N; ++i) { const float s = x[off + i]; buf[(size_t) i] = s * win[(size_t) i]; e += s * s; }
        frameRms.push_back ((float) std::sqrt (e / N));
        fft.perform (buf.data(), false);
        double num = 0, den = 1e-12, logSum = 0, linSum = 1e-12, fl = 0;
        for (int k = 1; k <= N / 2; ++k)
        {
            const float m = std::abs (buf[(size_t) k]);
            mag[(size_t) k] = m; avgMag[(size_t) k] += m;
            const double hz = k * sr / N;
            num += hz * m; den += m;
            logSum += std::log (m + 1e-9); linSum += m;
            fl += std::max (0.0f, m - prevMag[(size_t) k]);
        }
        prevMag = mag;
        flux.push_back ((float) fl);
        const double w = frameRms.back();
        centroidAcc += (num / den) * w;
        flatAcc += std::exp (logSum / (N / 2)) / (linSum / (N / 2)) * w;
        weightAcc += w;
    }
    if (weightAcc <= 1e-9) return r;
    r.spectralCentroidHz = (float) (centroidAcc / weightAcc);
    r.spectralFlatness = clamp ((float) (flatAcc / weightAcc), 0.0f, 1.0f);

    // long-term spectrum: roll-off, dominant peak, octave bands
    double total = 0; for (int k = 1; k <= N / 2; ++k) total += avgMag[(size_t) k] * avgMag[(size_t) k];
    double cum = 0; int peakK = 1;
    for (int k = 1; k <= N / 2; ++k)
    {
        cum += avgMag[(size_t) k] * avgMag[(size_t) k];
        if (r.spectralRolloffHz == 0.0f && cum >= 0.85 * total) r.spectralRolloffHz = (float) (k * sr / N);
        if (avgMag[(size_t) k] > avgMag[(size_t) peakK]) peakK = k;
    }
    r.dominantHz = (float) (peakK * sr / N);
    for (int b = 0; b < 8; ++b)
    {
        const double lo = 63.0 * std::pow (2.0, b) / std::sqrt (2.0), hi = lo * 2.0;
        double e = 1e-12;
        for (int k = 1; k <= N / 2; ++k) { const double hz = k * sr / N; if (hz >= lo && hz < hi) e += avgMag[(size_t) k] * avgMag[(size_t) k]; }
        r.bandEnergyDb[(size_t) b] = (float) (10.0 * std::log10 (e / (total + 1e-12)));
    }

    // transient detection: adaptive threshold peak picking on spectral flux
    const double frameSec = hop / sr;
    for (int f = 2; f + 2 < (int) flux.size(); ++f)
    {
        double local = 0; int cnt = 0;
        for (int k = std::max (0, f - 8); k <= std::min ((int) flux.size() - 1, f + 8); ++k) { local += flux[(size_t) k]; ++cnt; }
        local /= cnt;
        if (flux[(size_t) f] > 1.6 * local && flux[(size_t) f] >= flux[(size_t) f - 1] && flux[(size_t) f] > flux[(size_t) f + 1])
        {
            const float t = (float) (f * frameSec);
            if (r.onsetTimes.empty() || t - r.onsetTimes.back() > 0.03f) r.onsetTimes.push_back (t);
        }
    }
    r.onsetRate = (float) (r.onsetTimes.size() / r.durationSec);
    if (r.onsetTimes.size() > 3)
    {
        std::vector<float> iois; for (size_t i = 1; i < r.onsetTimes.size(); ++i) iois.push_back (r.onsetTimes[i] - r.onsetTimes[i - 1]);
        const float mean = std::accumulate (iois.begin(), iois.end(), 0.0f) / (float) iois.size();
        float var = 0; for (float v : iois) var += (v - mean) * (v - mean); var /= (float) iois.size();
        r.rhythmRegularity = clamp (1.0f - std::sqrt (var) / std::max (1e-3f, mean), 0.0f, 1.0f);
    }

    // envelope (256 points) and ADSR estimate around the loudest event
    const float maxRms = *std::max_element (frameRms.begin(), frameRms.end());
    r.envelope.resize (256);
    for (int i = 0; i < 256; ++i)
    {
        const size_t f = (size_t) ((double) i / 256.0 * frameRms.size());
        r.envelope[(size_t) i] = frameRms[std::min (f, frameRms.size() - 1)] / std::max (1e-9f, maxRms);
    }
    const size_t peakF = (size_t) (std::max_element (frameRms.begin(), frameRms.end()) - frameRms.begin());
    size_t a = peakF; while (a > 0 && frameRms[a - 1] > 0.1f * maxRms && frameRms[a - 1] < frameRms[a] * 1.02f) --a;
    r.attackSec = (float) ((peakF - a) * frameSec);
    size_t d = peakF; while (d + 1 < frameRms.size() && frameRms[d + 1] > 0.37f * maxRms) ++d;
    r.decaySec = (float) ((d - peakF) * frameSec);
    float tail = 0; size_t tc = 0; for (size_t f = d; f < std::min (frameRms.size(), d + (size_t) (0.5 / frameSec)); ++f) { tail += frameRms[f]; ++tc; }
    r.sustainLevel = tc ? clamp (tail / (float) tc / maxRms, 0.0f, 1.0f) : 0.0f;

    // texture: roughness = normalised frame-to-frame RMS fluctuation, density = flux peaks per second vs ceiling
    double rough = 0; for (size_t f = 1; f < frameRms.size(); ++f) rough += std::abs (frameRms[f] - frameRms[f - 1]);
    r.roughness = clamp ((float) (rough / frameRms.size() / std::max (1e-9f, maxRms)) * 8.0f, 0.0f, 1.0f);
    r.textureDensity = clamp (r.onsetRate / 30.0f, 0.0f, 1.0f);

    // loop detection: autocorrelation of the mean-removed envelope, lags 0.25 s … duration / 2
    {
        std::vector<float> e (frameRms); const float mean = std::accumulate (e.begin(), e.end(), 0.0f) / (float) e.size();
        for (auto& v : e) v -= mean;
        double e0 = 1e-12; for (float v : e) e0 += v * v;
        const int minLag = std::max (2, (int) (0.25 / frameSec)), maxLag = (int) e.size() / 2;
        double best = 0; int bestLag = 0;
        for (int lag = minLag; lag < maxLag; ++lag)
        {
            double c = 0; for (size_t i = 0; i + (size_t) lag < e.size(); ++i) c += e[i] * e[i + (size_t) lag];
            c /= e0;
            if (c > best) { best = c; bestLag = lag; }
        }
        r.loopConfidence = clamp ((float) best, 0.0f, 1.0f);
        r.loopPeriodSec = (float) (bestLag * frameSec);
    }

    char txt[512];
    std::snprintf (txt, sizeof (txt), "%.2fs | centroid %.0f Hz | peak %.0f Hz | %s | %.1f events/s | attack %.0f ms | %s%.2fs loop (%.0f%%)",
                   r.durationSec, r.spectralCentroidHz, r.dominantHz, r.spectralFlatness > 0.35f ? "noise-like" : "tonal",
                   r.onsetRate, r.attackSec * 1000.0f, r.loopConfidence > 0.5f ? "" : "weak ", r.loopPeriodSec, r.loopConfidence * 100.0f);
    r.summary = txt;
    r.valid = true;
    return r;
}
} // namespace natura
