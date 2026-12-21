// NATURA — Audio Reference Analysis Engine (offline, message thread).
// Spectral / transient / frequency / temporal / envelope / texture / loop analysis of an imported recording.
// The results GUIDE procedural synthesis (they are suggestions mapped onto parameters); this is not a claim
// that a recording can be identified or perfectly reconstructed.
#pragma once
#include "../Core/Common.h"
#include <string>

namespace natura
{
struct AnalysisResult
{
    bool valid = false;
    double durationSec = 0.0;
    float spectralCentroidHz = 0.0f;     // brightness
    float spectralFlatness = 0.0f;       // 0 tonal … 1 noise-like
    float spectralRolloffHz = 0.0f;      // 85 % energy frequency
    float dominantHz = 0.0f;             // strongest spectral peak (frequency analysis)
    std::array<float, 8> bandEnergyDb {}; // octave bands 63 Hz … 8 kHz
    std::vector<float> onsetTimes;       // seconds (transient detection)
    float onsetRate = 0.0f;              // events per second (temporal analysis)
    float rhythmRegularity = 0.0f;       // 0 random … 1 periodic
    float attackSec = 0.0f, decaySec = 0.0f, sustainLevel = 0.0f;   // envelope analysis (main event)
    std::vector<float> envelope;         // RMS curve, 256 points, 0..1
    float roughness = 0.0f;              // texture: amplitude-modulation depth 20–200 Hz region
    float textureDensity = 0.0f;         // texture: micro-event density 0..1
    float loopPeriodSec = 0.0f, loopConfidence = 0.0f;   // loop detection (envelope autocorrelation)
    std::string summary;                 // human-readable description for the GUI display
};

class ReferenceAnalyzer
{
public:
    static AnalysisResult analyze (const float* mono, int length, double sampleRate);
};
} // namespace natura
