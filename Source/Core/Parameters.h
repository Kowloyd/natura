// NATURA — central parameter registry (platform independent, no JUCE).
// The plugin layer builds its host-automatable parameters from this registry, while the
// DSP engine addresses parameters by integer index for real-time access.
#pragma once

#include "Common.h"
#include <string>

namespace natura
{
enum class ParamKind : uint8_t { Float, Bool, Choice };

struct ParamDef
{
    std::string id;           // stable host / preset id
    std::string name;         // display name
    ParamKind   kind = ParamKind::Float;
    float minV = 0.0f, maxV = 1.0f, defV = 0.0f;
    float centre = 0.0f;      // skew centre value (0 = linear)
    bool  symmetricSkew = false;
    float step = 0.0f;        // 0 = continuous; 1 = integer steps
    std::string unit;         // "Hz", "s", "%", "dB", "st"...
    std::vector<std::string> choices;
    bool modulatable = true;
    int  group = 0;           // GUI / randomiser group (see ParamGroup)

    bool hidden() const noexcept { return group < 0; }
    int numChoices() const noexcept { return (int) choices.size(); }
    /** Normalised mapping identical to juce::NormalisableRange skew-for-centre semantics. */
    float toNormalised (float v) const noexcept;
    float fromNormalised (float n) const noexcept;
    float skewExponent() const noexcept;
};

enum ParamGroup : int { GroupGlobal = 0, GroupSourceCommon, GroupSourcePhysical, GroupSourceBehaviour, GroupSourceArp,
                        GroupSub, GroupNoise, GroupSample, GroupMatrix, GroupEffect, GroupSequencer, GroupMotion };

namespace pid
{
    enum Global : int
    {
        MasterVolume, NaturalLevel, CinematicLevel, PureSynthesis, HybridBlend, PitchBendRange, FxRouting,
        PresetMorph, RandomIntensity,
        GLfo1Shape, GLfo1Rate, GLfo1Sync, GLfo1Division, GLfo1Depth,
        GLfo2Shape, GLfo2Rate, GLfo2Sync, GLfo2Division, GLfo2Depth,
        RandomRate, RandomSmooth,
        GlobalCount
    };

    enum Src : int
    {
        SOn, SLevel, SPan, SAttack, SDecay, SSustain, SRelease, SModAmount, SModRate, SFrequency, SResonance,
        SLfoShape, SLfoRate, SLfoSync, SLfoDivision, SLfoDepth, SLfoPhase, SLfoFade, SLfoDest,
        SHpfCutoff, SHpfRes,
        SArpOn, SArpMode, SArpRate, SArpSync, SArpDivision, SArpGate, SArpSwing, SArpOctaves, SArpSteps, SArpHold, SArpTarget,
        SOutput, SFxSend, SSpaceSend,
        SBehMode, SBehSpeed, SBehIntensity, SBehDuration, SBehRandom, SBehVariation, SBehTransition, SBehSequence, SBehTrigger,
        SPhys0,
        SrcCount = SPhys0 + kNumPhys
    };

    enum Sub : int
    {
        SubOn, SubWave, SubOctave, SubTune, SubLevel, SubDrive, SubAttack, SubDecay, SubSustain, SubRelease,
        SubLfoShape, SubLfoRate, SubLfoDepth, SubLfoDest, SubPan, SubOutput, SubFxSend,
        SubCount
    };

    enum Noise : int
    {
        NzOn, NzType, NzFilterType, NzFrequency, NzResonance, NzAttack, NzDecay, NzSustain, NzRelease,
        NzModAmount, NzModRate, NzLfoShape, NzLfoRate, NzLfoDepth, NzLfoDest, NzHpfCutoff, NzHpfRes,
        NzLevel, NzWidth, NzAir, NzFriction, NzFeather, NzWind, NzOrganic, NzPan, NzOutput, NzFxSend,
        NoiseCount
    };

    enum Sample : int
    {
        SmpOn, SmpMode, SmpLevel, SmpPan, SmpPitch, SmpKeyTrack, SmpStart, SmpLoop,
        SmpAttack, SmpDecay, SmpSustain, SmpRelease, SmpGrainPos, SmpGrainSize, SmpGrainDensity, SmpGrainSpray,
        SmpOutput, SmpFxSend,
        SampleCount
    };

    enum Matrix : int { MSource, MDest, MAmount, MPolarity, MCurve, MatrixCount };

    enum Fx : int { FxOn, FxMix, FxLevel, FxP0, FxStride = FxP0 + 7 };

    enum Seq : int
    {
        SeqOn, SeqMode, SeqRate, SeqSync, SeqDivision, SeqLength, SeqSwing, SeqGate, SeqVariation, SeqTrigger, SeqRoot,
        SeqTarget0,
        SeqStep0 = SeqTarget0 + kNumSources,          // per step: Active, Probability, Value
        SeqCount = SeqStep0 + kSeqSteps * 3
    };

    enum Motion : int { MotSync, MotLength, MotRate, MotSmooth, MotionCount };

    inline constexpr int kGlobalBase = 0;
    inline constexpr int kSrcBase    = kGlobalBase + GlobalCount;
    inline constexpr int kSubBase    = kSrcBase + kNumSources * SrcCount;
    inline constexpr int kNoiseBase  = kSubBase + SubCount;
    inline constexpr int kSampleBase = kNoiseBase + NoiseCount;
    inline constexpr int kMatrixBase = kSampleBase + SampleCount;
    inline constexpr int kFxBase     = kMatrixBase + kMatrixSlots * MatrixCount;
    inline constexpr int kSeqBase    = kFxBase + kNumEffects * FxStride;
    inline constexpr int kMotionBase = kSeqBase + SeqCount;
    inline constexpr int kNumParams  = kMotionBase + MotionCount;

    constexpr int global (int p) noexcept            { return kGlobalBase + p; }
    constexpr int src (int s, int p) noexcept        { return kSrcBase + s * SrcCount + p; }
    constexpr int phys (int s, int k) noexcept       { return src (s, SPhys0 + k); }
    constexpr int sub (int p) noexcept               { return kSubBase + p; }
    constexpr int noise (int p) noexcept             { return kNoiseBase + p; }
    constexpr int sample (int p) noexcept            { return kSampleBase + p; }
    constexpr int matrix (int slot, int p) noexcept  { return kMatrixBase + slot * MatrixCount + p; }
    constexpr int fx (int e, int p) noexcept         { return kFxBase + e * FxStride + p; }
    constexpr int fxParam (int e, int k) noexcept    { return fx (e, FxP0 + k); }
    constexpr int seq (int p) noexcept               { return kSeqBase + p; }
    constexpr int seqStep (int step, int field) noexcept { return kSeqBase + SeqStep0 + step * 3 + field; }
    constexpr int motion (int p) noexcept            { return kMotionBase + p; }
} // namespace pid

/** Modulation sources available to the global modulation matrix. */
namespace modsrc
{
    enum : int
    {
        None = 0,
        SourceLfo0 = 1,                          // 8 source LFOs
        SourceEnv0 = SourceLfo0 + kNumSources,   // 8 source envelopes (loudest voice)
        Behaviour0 = SourceEnv0 + kNumSources,   // 8 behaviour engines (intensity)
        NoiseGen   = Behaviour0 + kNumSources,
        GlobalLfo1, GlobalLfo2, Velocity, ModWheel, Aftertouch, MpePressure, MpeTimbre, PitchBend,
        RandomGen, SeqValue, SeqGate, MotionX, MotionY, MotionSpeed,
        Count
    };
}

struct SourceInfo
{
    const char* key;        // id prefix
    const char* title;      // panel title
    const char* shortName;  // parameter name prefix
};
extern const SourceInfo kSourceInfo[kNumSources];

struct EffectInfo
{
    const char* key;
    const char* title;
    int numParams;
};
extern const EffectInfo kEffectInfo[kNumEffects];

/** The registry. Built once, immutable afterwards, safe to read from any thread. */
class ParamRegistry
{
public:
    static const ParamRegistry& get();

    const ParamDef& def (int index) const noexcept { return defs[(size_t) index]; }
    int size() const noexcept { return (int) defs.size(); }
    int indexOf (const std::string& id) const noexcept;

    /** Parameter indices addressable by the modulation matrix (destination choice i+1). */
    const std::vector<int>& modDestinations() const noexcept { return modDests; }
    const std::vector<std::string>& modSourceNames() const noexcept { return modSrcNames; }

private:
    ParamRegistry();
    std::vector<ParamDef> defs;
    std::vector<int> modDests;
    std::vector<std::string> modSrcNames;
};

/** Real-time parameter snapshot: base values (from host) + modulation offsets. */
class ParamSnapshot
{
public:
    ParamSnapshot() : base ((size_t) pid::kNumParams, 0.0f), eff ((size_t) pid::kNumParams, 0.0f) {}
    float* baseData() noexcept { return base.data(); }
    float get (int i) const noexcept { return eff[(size_t) i]; }
    float getBase (int i) const noexcept { return base[(size_t) i]; }
    bool  getBool (int i) const noexcept { return eff[(size_t) i] >= 0.5f; }
    int   getInt (int i) const noexcept { return (int) std::lround (eff[(size_t) i]); }
    void  copyBaseToEffective() noexcept { std::memcpy (eff.data(), base.data(), base.size() * sizeof (float)); }
    void  setEffective (int i, float v) noexcept { eff[(size_t) i] = v; }
private:
    std::vector<float> base, eff;
};
} // namespace natura
