#include "Parameters.h"
#include <cassert>
#include <unordered_map>

namespace natura
{
const SourceInfo kSourceInfo[kNumSources] = {
    { "birds",   "BIRDS & WINGS",       "Birds" },
    { "animal",  "ANIMAL MOVEMENT",     "Animal" },
    { "foley",   "HUMAN FOLEY",         "Foley" },
    { "insects", "INSECTS & ORGANISMS", "Insects" },
    { "water",   "WATER & FLUID",       "Water" },
    { "wind",    "WIND & AIR",          "Wind" },
    { "earth",   "EARTH & VEGETATION",  "Earth" },
    { "organic", "ABSTRACT ORGANIC",    "Organic" },
};

const EffectInfo kEffectInfo[kNumEffects] = {
    { "smorph",  "SPECTRAL MORPH",      6 },
    { "gran",    "GRANULAR FREEZE",     7 },
    { "twarp",   "TIME WARP",           6 },
    { "reso",    "RESONATOR",           6 },
    { "glitch",  "GLITCH / STUTTER",    6 },
    { "fshift",  "FREQUENCY SHIFTER",   5 },
    { "space",   "CONVOLUTION / SPACE", 7 },
    { "doppler", "DOPPLER MOTION",      6 },
    { "pitch",   "PITCH DIMENSION",     7 },
    { "sdist",   "SPECTRAL DISTORTION", 5 },
    { "spatial", "SPATIAL MOTION",      6 },
    { "subh",    "SUB HARMONIC",        5 },
};

//==============================================================================
float ParamDef::skewExponent() const noexcept
{
    if (kind != ParamKind::Float) return 1.0f;
    if (symmetricSkew)
    {
        const float mid = 0.5f * (minV + maxV);
        if (centre <= mid || centre >= maxV) return 1.0f;
        return std::log (0.5f) / std::log ((centre - mid) / (maxV - mid));
    }
    if (centre <= minV || centre >= maxV) return 1.0f;
    return std::log (0.5f) / std::log ((centre - minV) / (maxV - minV));
}

float ParamDef::toNormalised (float v) const noexcept
{
    if (kind == ParamKind::Bool) return v >= 0.5f ? 1.0f : 0.0f;
    if (kind == ParamKind::Choice) { const int n = numChoices(); return n <= 1 ? 0.0f : clamp (v, 0.0f, (float) (n - 1)) / (float) (n - 1); }
    const float skew = skewExponent();
    const float p = clamp ((v - minV) / (maxV - minV), 0.0f, 1.0f);
    if (symmetricSkew)
    {
        const float d = 2.0f * p - 1.0f;
        const float s = std::pow (std::abs (d), skew);
        return 0.5f * (1.0f + (d < 0 ? -s : s));
    }
    return std::pow (p, skew);
}

float ParamDef::fromNormalised (float n) const noexcept
{
    n = clamp (n, 0.0f, 1.0f);
    if (kind == ParamKind::Bool) return n >= 0.5f ? 1.0f : 0.0f;
    if (kind == ParamKind::Choice) { const int c = numChoices(); return c <= 1 ? 0.0f : std::round (n * (float) (c - 1)); }
    const float skew = skewExponent();
    float p;
    if (symmetricSkew)
    {
        const float d = 2.0f * n - 1.0f;
        const float s = std::pow (std::abs (d), 1.0f / skew);
        p = 0.5f * (1.0f + (d < 0 ? -s : s));
    }
    else p = std::pow (n, 1.0f / skew);
    float v = minV + (maxV - minV) * p;
    if (step > 0.0f) v = minV + std::round ((v - minV) / step) * step;
    return clamp (v, minV, maxV);
}

//==============================================================================
namespace
{
struct PhysSpec { const char* key; const char* name; float minV, maxV, defV, centre; const char* unit; std::vector<std::string> choices; };

// Ten dedicated physical parameters per procedural source (see DSP docs in Source/Sources).
const std::vector<PhysSpec>& physSpecs (int s)
{
    static const std::vector<PhysSpec> specs[kNumSources] = {
        { // 01 Birds & Wings
          { "wingsize", "Wing Size", 0, 1, 0.5f, 0, "", {} },
          { "flaprate", "Flapping Rate", 0.5f, 30, 7, 6, "Hz", {} },
          { "flex", "Wing Flexibility", 0, 1, 0.5f, 0, "", {} },
          { "feather", "Feather Density", 0, 1, 0.6f, 0, "", {} },
          { "airres", "Air Resistance", 0, 1, 0.5f, 0, "", {} },
          { "speed", "Flight Speed", 0, 1, 0.5f, 0, "", {} },
          { "intensity", "Flight Intensity", 0, 1, 0.7f, 0, "", {} },
          { "asym", "Wing Asymmetry", 0, 1, 0.2f, 0, "", {} },
          { "aero", "Aerodynamic Noise", 0, 1, 0.35f, 0, "", {} },
          { "body", "Body Resonance", 0, 1, 0.4f, 0, "", {} } },
        { // 02 Animal Movement
          { "mass", "Body Mass", 0, 1, 0.4f, 0, "", {} },
          { "mspeed", "Movement Speed", 0, 1, 0.3f, 0, "", {} },
          { "stepfreq", "Step Frequency", 0.3f, 8, 1.8f, 2, "Hz", {} },
          { "impact", "Impact Force", 0, 1, 0.6f, 0, "", {} },
          { "footsize", "Foot Size", 0, 1, 0.5f, 0, "", {} },
          { "surface", "Surface Type", 0, 7, 0, 0, "", { "Dirt", "Grass", "Gravel", "Snow", "Mud", "Wood", "Stone", "Leaves" } },
          { "friction", "Friction", 0, 1, 0.3f, 0, "", {} },
          { "irregular", "Movement Irregularity", 0, 1, 0.2f, 0, "", {} },
          { "bodymove", "Body Movement", 0, 1, 0.3f, 0, "", {} },
          { "jump", "Jump Probability", 0, 1, 0.0f, 0, "", {} } },
        { // 03 Human Foley
          { "pace", "Pace", 0.5f, 4, 1.8f, 1.8f, "Hz", {} },
          { "weight", "Body Weight", 0, 1, 0.5f, 0, "", {} },
          { "shoe", "Shoe Hardness", 0, 1, 0.5f, 0, "", {} },
          { "surface", "Surface", 0, 7, 0, 0, "", { "Concrete", "Wood", "Gravel", "Grass", "Carpet", "Tile", "Snow", "Metal" } },
          { "steps", "Footsteps", 0, 1, 0.8f, 0, "", {} },
          { "cloth", "Clothing", 0, 1, 0.4f, 0, "", {} },
          { "breath", "Breathing", 0, 1, 0.25f, 0, "", {} },
          { "exertion", "Exertion", 0, 1, 0.3f, 0, "", {} },
          { "impacts", "Body Impacts", 0, 1, 0.3f, 0, "", {} },
          { "variation", "Variation", 0, 1, 0.3f, 0, "", {} } },
        { // 04 Insects & Organisms
          { "wingbeat", "Wing Beat", 5, 1000, 220, 150, "Hz", {} },
          { "bodysize", "Body Size", 0, 1, 0.5f, 0, "", {} },
          { "harmonics", "Buzz Harmonics", 0, 1, 0.6f, 0, "", {} },
          { "swarm", "Swarm Density", 0, 1, 0.0f, 0, "", {} },
          { "flutter", "Flutter", 0, 1, 0.3f, 0, "", {} },
          { "proximity", "Proximity", 0, 1, 0.6f, 0, "", {} },
          { "stridul", "Stridulation", 0, 1, 0.0f, 0, "", {} },
          { "chirprate", "Chirp Rate", 0.5f, 20, 4, 4, "Hz", {} },
          { "texture", "Organic Texture", 0, 1, 0.2f, 0, "", {} },
          { "wander", "Wander", 0, 1, 0.4f, 0, "", {} } },
        { // 05 Water & Fluid
          { "droprate", "Drop Rate", 0, 60, 6, 8, "/s", {} },
          { "dropsize", "Drop Size", 0, 1, 0.5f, 0, "", {} },
          { "flow", "Flow", 0, 1, 0.0f, 0, "", {} },
          { "bubbling", "Bubbling", 0, 1, 0.2f, 0, "", {} },
          { "turbulence", "Turbulence", 0, 1, 0.3f, 0, "", {} },
          { "splash", "Splash", 0, 1, 0.2f, 0, "", {} },
          { "viscosity", "Viscosity", 0, 1, 0.3f, 0, "", {} },
          { "underwater", "Underwater", 0, 1, 0.0f, 0, "", {} },
          { "impact", "Surface Impact", 0, 1, 0.4f, 0, "", {} },
          { "spread", "Stereo Spread", 0, 1, 0.6f, 0, "", {} } },
        { // 06 Wind & Air
          { "strength", "Strength", 0, 1, 0.5f, 0, "", {} },
          { "gustiness", "Gustiness", 0, 1, 0.5f, 0, "", {} },
          { "gustrate", "Gust Rate", 0.02f, 2, 0.2f, 0.25f, "Hz", {} },
          { "whistle", "Whistle", 0, 1, 0.3f, 0, "", {} },
          { "whistlepitch", "Whistle Pitch", 0, 1, 0.5f, 0, "", {} },
          { "focus", "Whistle Focus", 0, 1, 0.5f, 0, "", {} },
          { "turbulence", "Turbulence", 0, 1, 0.5f, 0, "", {} },
          { "pressure", "Air Pressure", 0, 1, 0.3f, 0, "", {} },
          { "airflow", "Airflow", 0, 1, 0.5f, 0, "", {} },
          { "movement", "Atmos Movement", 0, 1, 0.5f, 0, "", {} } },
        { // 07 Earth & Vegetation
          { "material", "Material", 0, 7, 0, 0, "", { "Leaves", "Branches", "Grass", "Wood", "Stones", "Gravel", "Soil", "Ice" } },
          { "activity", "Activity", 0, 1, 0.5f, 0, "", {} },
          { "force", "Force", 0, 1, 0.5f, 0, "", {} },
          { "hardness", "Hardness", 0, 1, 0.5f, 0, "", {} },
          { "size", "Size", 0, 1, 0.5f, 0, "", {} },
          { "moisture", "Moisture", 0, 1, 0.2f, 0, "", {} },
          { "crunch", "Crunch", 0, 1, 0.5f, 0, "", {} },
          { "breakrate", "Break Rate", 0, 1, 0.1f, 0, "", {} },
          { "drag", "Drag", 0, 1, 0.3f, 0, "", {} },
          { "spread", "Spread", 0, 1, 0.6f, 0, "", {} } },
        { // 08 Abstract Organic
          { "complexity", "Complexity", 0, 1, 0.5f, 0, "", {} },
          { "chaos", "Chaos", 0, 1, 0.3f, 0, "", {} },
          { "morph", "Morph", 0, 1, 0.5f, 0, "", {} },
          { "drone", "Drone", 0, 1, 0.6f, 0, "", {} },
          { "growth", "Growth", 0, 1, 0.3f, 0, "", {} },
          { "mutation", "Mutation", 0, 1, 0.3f, 0, "", {} },
          { "harmonicity", "Harmonicity", 0, 1, 0.3f, 0, "", {} },
          { "feedback", "Feedback", 0, 1, 0.3f, 0, "", {} },
          { "texture", "Texture", 0, 1, 0.3f, 0, "", {} },
          { "breath", "Breath", 0, 1, 0.2f, 0, "", {} } },
    };
    return specs[s];
}

struct FxSpec { const char* key; const char* name; float minV, maxV, defV, centre; const char* unit; std::vector<std::string> choices; bool symmetric = false; float step = 0; };

const std::vector<FxSpec>& fxSpecs (int e)
{
    static const std::vector<std::string> onOff { "Off", "On" };
    static const std::vector<FxSpec> specs[kNumEffects] = {
        { { "morph", "Morph", 0, 1, 0.5f, 0, "", {} }, { "stretch", "Harmonic Stretch", 0.5f, 2, 1, 1, "x", {} },
          { "movement", "Spectral Movement", 0, 1, 0.2f, 0, "", {} }, { "smear", "Smear", 0, 1, 0.5f, 0, "", {} },
          { "freeze", "Spectral Freeze", 0, 1, 0, 0, "", onOff }, { "tilt", "Tilt", -1, 1, 0, 0, "", {} } },
        { { "size", "Grain Size", 10, 500, 120, 100, "ms", {} }, { "density", "Density", 1, 100, 20, 20, "/s", {} },
          { "position", "Position", 0, 1, 0.2f, 0, "", {} }, { "pitch", "Pitch", -24, 24, 0, 0, "st", {} },
          { "random", "Randomization", 0, 1, 0.3f, 0, "", {} }, { "reverse", "Reverse", 0, 1, 0, 0, "", {} },
          { "freeze", "Freeze", 0, 1, 0, 0, "", onOff } },
        { { "stretch", "Time Stretch", 0.25f, 4, 2, 1, "x", {} }, { "window", "Window", 0.05f, 2, 0.5f, 0.5f, "s", {} },
          { "reverse", "Reverse", 0, 1, 0, 0, "", onOff }, { "grain", "Grain", 10, 200, 60, 0, "ms", {} },
          { "scatter", "Temporal Scatter", 0, 1, 0.1f, 0, "", {} }, { "feedback", "Feedback", 0, 0.9f, 0, 0, "", {} } },
        { { "material", "Material", 0, 3, 0, 0, "", { "Metal", "Wood", "Glass", "Organic" } },
          { "freq", "Frequency", 30, 2000, 220, 250, "Hz", {} }, { "decay", "Decay", 0.05f, 8, 1.5f, 1.5f, "s", {} },
          { "damping", "Damping", 0, 1, 0.4f, 0, "", {} }, { "drive", "Drive", 0, 1, 0.2f, 0, "", {} },
          { "spread", "Stereo Spread", 0, 1, 0.3f, 0, "", {} } },
        { { "division", "Division", 0, 15, 9, 0, "", { kSyncDivisionNames, kSyncDivisionNames + 16 } },
          { "prob", "Probability", 0, 1, 0.4f, 0, "", {} }, { "repeats", "Repeats", 1, 16, 4, 0, "", {}, false, 1 },
          { "fragment", "Fragmentation", 0, 1, 0, 0, "", {} }, { "random", "Random Playback", 0, 1, 0.3f, 0, "", {} },
          { "reverse", "Reverse", 0, 1, 0.2f, 0, "", {} } },
        { { "shift", "Shift Amount", -2000, 2000, 0, 300, "Hz", {}, true }, { "moddepth", "Mod Depth", 0, 1000, 0, 100, "Hz", {} },
          { "modrate", "Mod Rate", 0.01f, 10, 0.3f, 1, "Hz", {} }, { "stereo", "Stereo Offset", -200, 200, 0, 0, "Hz", {} },
          { "feedback", "Feedback", 0, 0.95f, 0, 0, "", {} } },
        { { "mode", "Mode", 0, 1, 0, 0, "", { "Algorithmic", "Convolution" } }, { "size", "Room Size", 0, 1, 0.6f, 0, "", {} },
          { "decay", "Decay", 0.2f, 20, 3, 3, "s", {} }, { "damping", "Damping", 0, 1, 0.4f, 0, "", {} },
          { "predelay", "Pre-Delay", 0, 250, 20, 0, "ms", {} }, { "width", "Width", 0, 1, 1, 0, "", {} },
          { "modulation", "Modulation", 0, 1, 0.3f, 0, "", {} } },
        { { "trajectory", "Trajectory", 0, 4, 0, 0, "", { "Fly-By", "Circle", "Approach", "Recede", "Motion Path" } },
          { "velocity", "Velocity", 1, 340, 30, 40, "m/s", {} }, { "distance", "Distance", 1, 100, 5, 10, "m", {} },
          { "shift", "Frequency Shift", 0, 1, 1, 0, "", {} }, { "width", "Width", 0, 1, 1, 0, "", {} },
          { "air", "Air Absorption", 0, 1, 0.5f, 0, "", {} } },
        { { "shift", "Pitch Shift", -24, 24, 0, 0, "st", {} }, { "interval", "Harmony Interval", -24, 24, 7, 0, "st", {} },
          { "harmony", "Harmonizer", 0, 1, 0, 0, "", {} }, { "micro", "Micro Pitch", 0, 50, 8, 0, "ct", {} },
          { "modrate", "Pitch Mod Rate", 0.01f, 10, 0.5f, 1, "Hz", {} }, { "moddepth", "Pitch Mod Depth", 0, 100, 0, 0, "ct", {} },
          { "window", "Window", 20, 120, 60, 0, "ms", {} } },
        { { "drive", "Spectral Saturation", 0, 1, 0.4f, 0, "", {} }, { "destroy", "Harmonic Destruction", 0, 1, 0, 0, "", {} },
          { "fold", "Spectral Fold", 0, 1, 0, 0, "", {} }, { "dynamics", "Dynamics", -1, 1, 0, 0, "", {} },
          { "tilt", "Tilt", -1, 1, 0, 0, "", {} } },
        { { "position", "Stereo Position", -1, 1, 0, 0, "", {} }, { "width", "Width", 0, 2, 1, 0, "", {} },
          { "movement", "Movement", 0, 1, 0, 0, "", {} }, { "rate", "Movement Rate", 0.01f, 10, 0.2f, 0.5f, "Hz", {} },
          { "distance", "Distance", 0, 1, 0, 0, "", {} }, { "follow", "Follow Motion", 0, 1, 0, 0, "", onOff } },
        { { "freq", "Frequency", 30, 250, 120, 100, "Hz", {} }, { "intensity", "Intensity", 0, 1, 0.5f, 0, "", {} },
          { "octave", "Octave Blend", 0, 1, 0, 0, "", {} }, { "enhance", "Low Enhance", 0, 1, 0.3f, 0, "", {} },
          { "drive", "Drive", 0, 1, 0.2f, 0, "", {} } },
    };
    return specs[e];
}

const std::vector<std::string> kLfoShapes { "Sine", "Triangle", "Square", "Saw Up", "Saw Down", "Random", "Sample & Hold" };
const std::vector<std::string> kDivisions (kSyncDivisionNames, kSyncDivisionNames + 16);
const std::vector<std::string> kOutputs { "Main + FX", "Dry Only", "FX Only" };
} // namespace

//==============================================================================
const ParamRegistry& ParamRegistry::get()
{
    static const ParamRegistry instance;
    return instance;
}

int ParamRegistry::indexOf (const std::string& id) const noexcept
{
    static const std::unordered_map<std::string, int> map = [this]
    {
        std::unordered_map<std::string, int> m;
        for (int i = 0; i < (int) defs.size(); ++i) m[defs[(size_t) i].id] = i;
        return m;
    }();
    auto it = map.find (id);
    return it == map.end() ? -1 : it->second;
}

ParamRegistry::ParamRegistry()
{
    defs.reserve ((size_t) pid::kNumParams);
    int group = GroupGlobal;

    auto F = [&] (std::string id, std::string name, float mn, float mx, float df, float centre = 0, std::string unit = {}, float step = 0, bool symmetric = false)
    {
        ParamDef d; d.id = std::move (id); d.name = std::move (name); d.kind = ParamKind::Float;
        d.minV = mn; d.maxV = mx; d.defV = df; d.centre = centre; d.unit = std::move (unit); d.step = step; d.symmetricSkew = symmetric; d.group = group;
        defs.push_back (std::move (d));
    };
    auto B = [&] (std::string id, std::string name, bool df)
    {
        ParamDef d; d.id = std::move (id); d.name = std::move (name); d.kind = ParamKind::Bool;
        d.minV = 0; d.maxV = 1; d.defV = df ? 1.0f : 0.0f; d.modulatable = false; d.group = group;
        d.choices = { "Off", "On" };
        defs.push_back (std::move (d));
    };
    auto C = [&] (std::string id, std::string name, std::vector<std::string> choices, int df)
    {
        ParamDef d; d.id = std::move (id); d.name = std::move (name); d.kind = ParamKind::Choice;
        d.minV = 0; d.maxV = (float) (choices.size() - 1); d.defV = (float) df; d.modulatable = false; d.group = group;
        d.choices = std::move (choices);
        defs.push_back (std::move (d));
    };

    // --- Global -------------------------------------------------------------
    group = GroupGlobal;
    F ("master_volume", "Master Volume", -60, 6, 0, -12, "dB");          defs.back().modulatable = false;
    F ("natural_level", "Natural Level", 0, 1, 1);
    F ("cinematic_level", "Cinematic Level", 0, 1, 1);
    B ("pure_synthesis", "Pure Synthesis", true);
    F ("hybrid_blend", "Hybrid Blend", 0, 1, 0.5f);
    F ("pb_range", "Pitch Bend Range", 1, 24, 2, 0, "st", 1);           defs.back().modulatable = false;
    C ("fx_routing", "FX Routing", { "Serial", "Parallel" }, 0);
    F ("preset_morph", "Preset Morph", 0, 1, 0, 0, "%");                defs.back().modulatable = false;
    F ("random_intensity", "Random Intensity", 0, 1, 0.5f);             defs.back().modulatable = false;
    for (int l = 0; l < 2; ++l)
    {
        const std::string p = "glfo" + std::to_string (l + 1) + "_";
        const std::string n = "Global LFO " + std::to_string (l + 1) + " ";
        C (p + "shape", n + "Shape", kLfoShapes, 0);
        F (p + "rate", n + "Rate", 0.01f, 40, l == 0 ? 0.25f : 2.0f, 2, "Hz");
        B (p + "sync", n + "Sync", false);
        C (p + "division", n + "Division", kDivisions, 3);
        F (p + "depth", n + "Depth", 0, 1, 1);
    }
    F ("random_rate", "Random Rate", 0.05f, 30, 2, 3, "Hz");
    F ("random_smooth", "Random Smooth", 0, 1, 0.3f);
    assert ((int) defs.size() == pid::kSrcBase);

    // --- Sources ------------------------------------------------------------
    for (int s = 0; s < kNumSources; ++s)
    {
        const std::string p = std::string ("s") + std::to_string (s + 1) + "_";
        const std::string n = std::string (kSourceInfo[s].shortName) + " ";
        group = GroupSourceCommon;
        B (p + "on", n + "On", s == 0);
        F (p + "level", n + "Level", 0, 1, 0.7f);
        F (p + "pan", n + "Pan", -1, 1, 0);
        F (p + "attack", n + "Attack", 0.001f, 10, 0.005f, 0.3f, "s");
        F (p + "decay", n + "Decay", 0.001f, 10, 0.3f, 0.5f, "s");
        F (p + "sustain", n + "Sustain", 0, 1, 0.85f);
        F (p + "release", n + "Release", 0.001f, 15, 0.6f, 0.8f, "s");
        F (p + "modamount", n + "Mod Amount", 0, 1, 0.2f);
        F (p + "modrate", n + "Mod Rate", 0.01f, 20, 0.5f, 1, "Hz");
        F (p + "frequency", n + "Frequency", -3, 3, 0, 0, "oct");
        F (p + "resonance", n + "Resonance", 0, 1, 0.3f);
        C (p + "lfo_shape", n + "LFO Shape", kLfoShapes, 0);
        F (p + "lfo_rate", n + "LFO Rate", 0.01f, 40, 1, 2, "Hz");
        B (p + "lfo_sync", n + "LFO Sync", false);
        C (p + "lfo_division", n + "LFO Division", kDivisions, 3);
        F (p + "lfo_depth", n + "LFO Depth", 0, 1, 0);
        F (p + "lfo_phase", n + "LFO Phase", 0, 360, 0, 0, "deg");
        F (p + "lfo_fade", n + "LFO Fade In", 0, 10, 0, 1, "s");
        C (p + "lfo_dest", n + "LFO Destination", { "Frequency", "Resonance", "Level", "Pan", "HPF Cutoff", "Physical A", "Physical B", "Mod Amount" }, 0);
        F (p + "hpf_cutoff", n + "HPF Cutoff", 20, 8000, 20, 400, "Hz");
        F (p + "hpf_res", n + "HPF Resonance", 0, 1, 0.1f);
        group = GroupSourceArp;
        B (p + "arp_on", n + "Arp On", false);
        C (p + "arp_mode", n + "Arp Mode", { "Up", "Down", "Up/Down", "Random", "As Played" }, 0);
        F (p + "arp_rate", n + "Arp Rate", 0.5f, 30, 6, 6, "Hz");
        B (p + "arp_sync", n + "Arp MIDI Sync", true);
        C (p + "arp_division", n + "Arp Division", kDivisions, 9);
        F (p + "arp_gate", n + "Arp Gate", 0.05f, 1, 0.6f);
        F (p + "arp_swing", n + "Arp Swing", 0, 0.75f, 0);
        F (p + "arp_octaves", n + "Arp Octave Range", 1, 4, 1, 0, "", 1);
        F (p + "arp_steps", n + "Arp Step Count", 1, 32, 8, 0, "", 1);
        B (p + "arp_hold", n + "Arp Hold", false);
        C (p + "arp_target", n + "Arp Target", { "Notes", "Procedural Events" }, 0);
        group = GroupSourceCommon;
        C (p + "output", n + "Output Routing", kOutputs, 0);
        F (p + "fxsend", n + "FX Send", 0, 1, 0.35f);
        F (p + "spacesend", n + "Space Send", 0, 1, 0.15f);
        group = GroupSourceBehaviour;
        C (p + "beh_mode", n + "Behaviour Mode", { "Off", "One-Shot", "Loop", "Hold & Release" }, 3);
        F (p + "beh_speed", n + "Behaviour Speed", 0.25f, 4, 1, 1, "x");
        F (p + "beh_intensity", n + "Behaviour Intensity", 0, 1, 0.7f);
        F (p + "beh_duration", n + "Behaviour Duration", 0.25f, 4, 1, 1, "x");
        F (p + "beh_random", n + "Behaviour Randomness", 0, 1, 0.3f);
        F (p + "beh_variation", n + "Behaviour Variation", 0, 1, 0.3f);
        F (p + "beh_transition", n + "Transition Time", 0.01f, 3, 0.3f, 0.4f, "s");
        C (p + "beh_sequence", n + "Event Sequence", { "Full", "Short", "Reverse", "Random Order" }, 0);
        C (p + "beh_trigger", n + "Event Trigger", { "MIDI Note", "Arpeggiator", "Event Sequencer", "Continuous" }, 0);
        group = GroupSourcePhysical;
        for (const auto& ps : physSpecs (s))
        {
            if (! ps.choices.empty()) C (p + ps.key, n + ps.name, ps.choices, (int) ps.defV);
            else F (p + ps.key, n + ps.name, ps.minV, ps.maxV, ps.defV, ps.centre, ps.unit);
        }
    }
    assert ((int) defs.size() == pid::kSubBase);

    // --- Sub oscillator -----------------------------------------------------
    group = GroupSub;
    B ("sub_on", "Sub On", false);
    C ("sub_wave", "Sub Waveform", { "Sine", "Triangle", "Square", "Saw" }, 0);
    C ("sub_octave", "Sub Octave", { "-1", "-2", "-3" }, 0);
    F ("sub_tune", "Sub Tune", -12, 12, 0, 0, "st");
    F ("sub_level", "Sub Level", 0, 1, 0.6f);
    F ("sub_drive", "Sub Drive", 0, 1, 0);
    F ("sub_attack", "Sub Attack", 0.001f, 10, 0.005f, 0.3f, "s");
    F ("sub_decay", "Sub Decay", 0.001f, 10, 0.3f, 0.5f, "s");
    F ("sub_sustain", "Sub Sustain", 0, 1, 1);
    F ("sub_release", "Sub Release", 0.001f, 15, 0.3f, 0.8f, "s");
    C ("sub_lfo_shape", "Sub LFO Shape", kLfoShapes, 0);
    F ("sub_lfo_rate", "Sub LFO Rate", 0.01f, 40, 4, 2, "Hz");
    F ("sub_lfo_depth", "Sub LFO Depth", 0, 1, 0);
    C ("sub_lfo_dest", "Sub LFO Destination", { "Pitch", "Level", "Drive" }, 0);
    F ("sub_pan", "Sub Pan", -1, 1, 0);
    C ("sub_output", "Sub Output Routing", kOutputs, 1);
    F ("sub_fxsend", "Sub FX Send", 0, 1, 0);
    assert ((int) defs.size() == pid::kNoiseBase);

    // --- Noise generator ----------------------------------------------------
    group = GroupNoise;
    B ("nz_on", "Noise On", false);
    C ("nz_type", "Noise Type", { "White", "Pink", "Brown", "Blue", "Violet", "Digital", "Organic" }, 1);
    C ("nz_filter", "Noise Filter Type", { "Low Pass", "Band Pass", "High Pass" }, 0);
    F ("nz_freq", "Noise Frequency", 20, 20000, 8000, 1000, "Hz");
    F ("nz_res", "Noise Resonance", 0, 1, 0.2f);
    F ("nz_attack", "Noise Attack", 0.001f, 10, 0.01f, 0.3f, "s");
    F ("nz_decay", "Noise Decay", 0.001f, 10, 0.3f, 0.5f, "s");
    F ("nz_sustain", "Noise Sustain", 0, 1, 0.8f);
    F ("nz_release", "Noise Release", 0.001f, 15, 0.5f, 0.8f, "s");
    F ("nz_modamount", "Noise Mod Amount", 0, 1, 0.1f);
    F ("nz_modrate", "Noise Mod Rate", 0.01f, 20, 0.5f, 1, "Hz");
    C ("nz_lfo_shape", "Noise LFO Shape", kLfoShapes, 0);
    F ("nz_lfo_rate", "Noise LFO Rate", 0.01f, 40, 1, 2, "Hz");
    F ("nz_lfo_depth", "Noise LFO Depth", 0, 1, 0);
    C ("nz_lfo_dest", "Noise LFO Destination", { "Frequency", "Level", "Pan", "Width" }, 0);
    F ("nz_hpf_cutoff", "Noise HPF Cutoff", 20, 8000, 20, 400, "Hz");
    F ("nz_hpf_res", "Noise HPF Resonance", 0, 1, 0.1f);
    F ("nz_level", "Noise Level", 0, 1, 0.4f);
    F ("nz_width", "Noise Stereo Width", 0, 1, 0.6f);
    F ("nz_air", "Noise Air", 0, 1, 0);
    F ("nz_friction", "Noise Friction", 0, 1, 0);
    F ("nz_feather", "Noise Feather", 0, 1, 0);
    F ("nz_wind", "Noise Wind", 0, 1, 0);
    F ("nz_organic", "Noise Organic", 0, 1, 0);
    F ("nz_pan", "Noise Pan", -1, 1, 0);
    C ("nz_output", "Noise Output Routing", kOutputs, 0);
    F ("nz_fxsend", "Noise FX Send", 0, 1, 0.3f);
    assert ((int) defs.size() == pid::kSampleBase);

    // --- Sample / hybrid ----------------------------------------------------
    group = GroupSample;
    B ("smp_on", "Sample On", false);
    C ("smp_mode", "Sample Mode", { "Playback", "Granular" }, 0);
    F ("smp_level", "Sample Level", 0, 1, 0.7f);
    F ("smp_pan", "Sample Pan", -1, 1, 0);
    F ("smp_pitch", "Sample Pitch", -24, 24, 0, 0, "st");
    B ("smp_keytrack", "Sample Key Track", true);
    F ("smp_start", "Sample Start", 0, 1, 0);
    B ("smp_loop", "Sample Loop", false);
    F ("smp_attack", "Sample Attack", 0.001f, 10, 0.002f, 0.3f, "s");
    F ("smp_decay", "Sample Decay", 0.001f, 10, 0.3f, 0.5f, "s");
    F ("smp_sustain", "Sample Sustain", 0, 1, 1);
    F ("smp_release", "Sample Release", 0.001f, 15, 0.3f, 0.8f, "s");
    F ("smp_gpos", "Grain Position", 0, 1, 0.3f);
    F ("smp_gsize", "Grain Size", 10, 500, 90, 100, "ms");
    F ("smp_gdensity", "Granular Density", 1, 100, 25, 20, "/s");
    F ("smp_gspray", "Grain Spray", 0, 1, 0.2f);
    C ("smp_output", "Sample Output Routing", kOutputs, 0);
    F ("smp_fxsend", "Sample FX Send", 0, 1, 0.3f);
    assert ((int) defs.size() == pid::kMatrixBase);

    // --- Modulation matrix --------------------------------------------------
    // Build source names and destination list first (destinations are all modulatable float params defined so far,
    // plus effect parameters which are registered below: we therefore fill the destination list after FX).
    modSrcNames = { "None" };
    for (int s = 0; s < kNumSources; ++s) modSrcNames.push_back (std::string ("LFO ") + kSourceInfo[s].shortName);
    for (int s = 0; s < kNumSources; ++s) modSrcNames.push_back (std::string ("Env ") + kSourceInfo[s].shortName);
    for (int s = 0; s < kNumSources; ++s) modSrcNames.push_back (std::string ("Behaviour ") + kSourceInfo[s].shortName);
    for (auto* nm : { "Noise Generator", "Global LFO 1", "Global LFO 2", "Velocity", "Mod Wheel", "Aftertouch",
                      "MPE Pressure", "MPE Timbre", "Pitch Bend", "Random", "Seq Value", "Seq Gate",
                      "Motion X", "Motion Y", "Motion Speed" })
        modSrcNames.push_back (nm);
    assert ((int) modSrcNames.size() == modsrc::Count);

    const size_t matrixStart = defs.size();
    group = GroupMatrix;
    for (int m = 0; m < kMatrixSlots; ++m)
    {
        const std::string p = "mm" + std::to_string (m + 1) + "_";
        const std::string n = "Matrix " + std::to_string (m + 1) + " ";
        C (p + "source", n + "Source", modSrcNames, 0);
        C (p + "dest", n + "Destination", { "None" }, 0);   // filled below
        F (p + "amount", n + "Amount", -1, 1, 0);           defs.back().modulatable = false;
        C (p + "polarity", n + "Polarity", { "Bipolar", "Unipolar" }, 0);
        C (p + "curve", n + "Curve", { "Linear", "Exponential", "Logarithmic", "S-Curve" }, 0);
    }
    assert ((int) defs.size() == pid::kFxBase);

    // --- Effects ------------------------------------------------------------
    group = GroupEffect;
    for (int e = 0; e < kNumEffects; ++e)
    {
        const std::string p = std::string ("fx_") + kEffectInfo[e].key + "_";
        const std::string n = std::string (kEffectInfo[e].title) + " ";
        B (p + "on", n + "On", false);
        F (p + "mix", n + "Mix", 0, 1, 0.4f);
        F (p + "level", n + "Level", -24, 12, 0, 0, "dB");
        const auto& sp = fxSpecs (e);
        assert ((int) sp.size() == kEffectInfo[e].numParams);
        for (int k = 0; k < 7; ++k)
        {
            if (k < (int) sp.size())
            {
                const auto& f = sp[(size_t) k];
                if (! f.choices.empty()) C (p + f.key, n + f.name, f.choices, (int) f.defV);
                else F (p + f.key, n + f.name, f.minV, f.maxV, f.defV, f.centre, f.unit, f.step, f.symmetric);
            }
            else
            {
                // Unused stride slot: kept as an internal, hidden placeholder index so that effect parameter
                // addressing stays arithmetic. It is NOT exposed to the host (see isHidden()).
                ParamDef d; d.id = p + "reserved" + std::to_string (k); d.name = "reserved"; d.kind = ParamKind::Float;
                d.modulatable = false; d.group = -1; defs.push_back (d);
            }
        }
    }
    assert ((int) defs.size() == pid::kSeqBase);

    // --- Event sequencer ----------------------------------------------------
    group = GroupSequencer;
    B ("seq_on", "Sequencer On", false);
    C ("seq_mode", "Sequencer Mode", { "Notes", "Procedural Events", "Behaviour Stage" }, 1);
    F ("seq_rate", "Sequencer Rate", 0.25f, 30, 4, 4, "Hz");
    B ("seq_sync", "Sequencer Sync", true);
    C ("seq_division", "Sequencer Division", kDivisions, 9);
    F ("seq_length", "Sequencer Length", 1, 16, 16, 0, "", 1);
    F ("seq_swing", "Sequencer Swing", 0, 0.75f, 0);
    F ("seq_gate", "Sequencer Duration", 0.05f, 1, 0.5f);
    F ("seq_variation", "Sequencer Variation", 0, 1, 0.2f);
    C ("seq_trigger", "Sequencer Trigger", { "Free Run", "Transport", "MIDI Gate" }, 1);
    F ("seq_root", "Sequencer Root Note", 24, 96, 60, 0, "", 1);  defs.back().modulatable = false;
    for (int s = 0; s < kNumSources; ++s)
        B ("seq_target" + std::to_string (s + 1), std::string ("Sequencer To ") + kSourceInfo[s].shortName, s == 0);
    for (int st = 0; st < kSeqSteps; ++st)
    {
        const std::string p = "seq_st" + std::to_string (st + 1) + "_";
        const std::string n = "Step " + std::to_string (st + 1) + " ";
        B (p + "active", n + "Active", st % 4 == 0);
        F (p + "prob", n + "Probability", 0, 1, 1);
        F (p + "value", n + "Value", 0, 1, 0.7f);
    }
    assert ((int) defs.size() == pid::kMotionBase);

    // --- Motion designer ----------------------------------------------------
    group = GroupMotion;
    B ("mot_sync", "Motion Sync", true);
    F ("mot_length", "Motion Length", 1, 64, 8, 8, "beats", 1);
    F ("mot_rate", "Motion Time", 0.5f, 60, 8, 8, "s");
    F ("mot_smooth", "Motion Smoothing", 0, 1, 0.5f);
    assert ((int) defs.size() == pid::kNumParams);

    // --- Matrix destinations (all modulatable float parameters) -------------
    std::vector<std::string> destNames { "None" };
    for (int i = 0; i < (int) defs.size(); ++i)
    {
        const auto& d = defs[(size_t) i];
        if (d.kind == ParamKind::Float && d.modulatable && d.group >= 0 && d.group != GroupMatrix)
        {
            modDests.push_back (i);
            destNames.push_back (d.name);
        }
    }
    for (int m = 0; m < kMatrixSlots; ++m)
    {
        auto& d = defs[matrixStart + (size_t) (m * pid::MatrixCount + pid::MDest)];
        d.choices = destNames;
        d.maxV = (float) (destNames.size() - 1);
    }
}
} // namespace natura
