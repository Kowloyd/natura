// NATURA — JUCE plugin wrapper (VST3 / AU / Standalone; AAX-ready). The DSP lives in Source/Core etc.
#pragma once
#include <JuceHeader.h>
#include <set>
#include "../Core/NaturaEngine.h"
#include "../AudioAnalysis/ReferenceAnalyzer.h"
#include "../Presets/PresetManager.h"

class NaturaProcessor final : public juce::AudioProcessor
{
public:
    NaturaProcessor();
    ~NaturaProcessor() override;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "NATURA"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return presets.currentPresetName(); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- shared with the editor ---
    juce::AudioProcessorValueTreeState apvts;
    natura::NaturaEngine& engine() noexcept { return synth; }
    PresetManager& presetManager() noexcept { return presets; }
    juce::RangedAudioParameter* param (int index) const noexcept { return params[(size_t) index]; }
    int indexOf (const juce::String& id) const noexcept { return natura::ParamRegistry::get().indexOf (id.toStdString()); }

    // MIDI learn
    void startMidiLearn (int paramIndex) noexcept { learnTarget.store (paramIndex); }
    void clearMidiLearn (int paramIndex) noexcept;
    int  ccForParam (int paramIndex) const noexcept;
    bool isLearning() const noexcept { return learnTarget.load() >= 0; }

    // randomiser locks
    bool isLocked (int paramIndex) const { return locked.count (paramIndex) > 0; }
    void setLocked (int paramIndex, bool shouldLock) { if (shouldLock) locked.insert (paramIndex); else locked.erase (paramIndex); }
    const std::set<int>& lockedParams() const noexcept { return locked; }

    // effect order
    void setEffectOrder (const std::array<int, natura::kNumEffects>& order);
    std::array<int, natura::kNumEffects> getEffectOrder() const;

    // motion designer
    void setMotionPoints (const std::vector<juce::Point<float>>& pts);
    std::vector<juce::Point<float>> getMotionPoints() const;

    // samples / analysis / IR
    bool loadSample (const juce::File& f);
    bool loadImpulseResponse (const juce::File& f);
    void clearImpulseResponse();
    juce::String sampleName() const { return sampleFile.getFileName(); }
    juce::String irName() const { return irFile.getFileName(); }
    const natura::AnalysisResult& analysis() const noexcept { return analysisResult; }
    void applyAnalysisToSource (int sourceIndex, int what);   // 0 envelope, 1 spectrum, 2 rhythm

    // spectrum feed for the display (lock-free single producer / consumer)
    int readScope (float* dest, int maxSamples);

    // preset morph
    void setMorphSlot (int ab);   // captures current state into A (0) or B (1)
    bool hasMorphSlots() const noexcept { return morphA.isValid() && morphB.isValid(); }

    juce::AudioFormatManager formats;

private:
    /** Housekeeping on a dedicated thread (not a juce::Timer): it is stopped and joined deterministically in the
        destructor, so it can never run on a deleted instance — even when a host destroys plugins off the message thread. */
    struct Housekeeper final : public juce::Thread
    {
        explicit Housekeeper (NaturaProcessor& p) : juce::Thread ("NATURA housekeeping"), owner (p) {}
        void run() override { while (! threadShouldExit()) { owner.housekeeping(); wait (33); } }
        NaturaProcessor& owner;
    };
    void housekeeping();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::ValueTree makeExtraState() const;
    void restoreExtraState (const juce::ValueTree& extra);
    void applyMorph (float amount);

    natura::NaturaEngine synth;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> raw;
    std::vector<natura::MidiEvent> midiEvents;
    PresetManager presets;

    // MIDI learn: cc → param (audio thread reads), updates handed to the message thread via a FIFO
    std::array<std::atomic<int>, 128> ccMap;
    std::atomic<int> learnTarget { -1 };
    juce::AbstractFifo learnFifo { 256 };
    std::array<std::pair<int, float>, 256> learnQueue {};
    std::atomic<bool> learnMapChanged { false };

    juce::AbstractFifo scopeFifo { 1 << 14 };
    std::vector<float> scopeData;

    std::set<int> locked;
    juce::File sampleFile, irFile;
    natura::AnalysisResult analysisResult;
    juce::ValueTree morphA, morphB;
    float lastMorph = -1.0f;
    double currentRate = 48000.0;
    std::atomic<bool> prepared { false };
    Housekeeper housekeeper { *this };   // declared last: constructed after, destroyed before everything it touches

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NaturaProcessor)
};
