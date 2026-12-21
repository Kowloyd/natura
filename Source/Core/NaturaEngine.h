// NATURA — top level, platform-independent synthesis engine. No JUCE dependency.
#pragma once
#include "Parameters.h"
#include "../Sources/SourceModule.h"
#include "../Sources/AuxGenerators.h"
#include "../Modulation/ModMatrix.h"
#include "../Sequencer/EventSequencer.h"
#include "../Spatial/MotionDesigner.h"
#include "../Effects/FxRack.h"

namespace natura
{
class NaturaEngine
{
public:
    NaturaEngine();
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Host values must be written into snapshot().baseData() before process(). */
    ParamSnapshot& snapshot() noexcept { return ps; }

    void process (float* outL, float* outR, int numSamples, const MidiEvent* events, int numEvents, const TransportInfo& transport) noexcept;

    // --- access for the plugin / GUI layer ---
    SourceModule& source (int s) noexcept { return sources[(size_t) s]; }
    FxRack& fxRack() noexcept { return rack; }
    MotionPath& motionPath() noexcept { return path; }
    const MotionState& motionState() const noexcept { return motion.current(); }
    SampleSlot& sampleSlot() noexcept { return samples; }
    EventSequencer& sequencer() noexcept { return seq; }
    const ModMatrix& matrix() const noexcept { return mm; }
    float modSourceValue (int s) const noexcept { return modValues[(size_t) clamp (s, 0, modsrc::Count - 1)]; }

    std::atomic<float> peakL { 0.0f }, peakR { 0.0f };

private:
    void handleMidi (const MidiEvent& e) noexcept;
    void gatherModSources (int n) noexcept;
    void routeModule (const float* l, const float* r, int n, int output, float fxSend, float spaceSend, float gain) noexcept;

    double sr = 48000.0;
    ParamSnapshot ps;
    std::array<SourceModule, kNumSources> sources;
    SubOscModule sub;
    NoiseModule noiseGen;
    SampleModule samplePlayer;
    SampleSlot samples;
    EventSequencer seq;
    MotionDesigner motion;
    MotionPath path;
    ModMatrix mm;
    FxRack rack;
    LFO glfo1, glfo2;
    ExpressionState expr;
    Rng randomGen;
    float randomTarget = 0.0f, randomValue = 0.0f, randomPhase = 0.0f;
    std::array<float, modsrc::Count> modValues {};
    bool sustainDown = false;
    int heldNotes = 0;
    std::array<float, kControlBlock> dryL {}, dryR {}, fxL {}, fxR {}, spL {}, spR {}, tmpL {}, tmpR {};
    LFO::Settings glfoSettings1, glfoSettings2;
    void allNotesOff() noexcept;
};
} // namespace natura
