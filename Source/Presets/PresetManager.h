// NATURA — preset management: 500 factory slots, 500 user slots, categories, search, favourites,
// save / save-as / rename / delete / import / export, per-effect presets, controlled randomisation.
#pragma once
#include <JuceHeader.h>
#include <functional>
#include <set>

struct PresetInfo
{
    juce::String name, category;
    bool factory = true;
    int factoryIndex = -1;
    juce::File file;
    bool favourite = false;
    juce::String key() const { return (factory ? "F:" : "U:") + category + "/" + name; }
};

class PresetManager
{
public:
    static constexpr int kFactorySlots = 500, kUserSlots = 500;
    static const juce::StringArray& categories();

    PresetManager (juce::AudioProcessorValueTreeState& state,
                   std::function<juce::ValueTree()> getExtra,
                   std::function<void (const juce::ValueTree&)> setExtra);

    void refresh();
    const juce::Array<PresetInfo>& all() const noexcept { return presets; }
    juce::Array<PresetInfo> search (const juce::String& text, const juce::String& category, bool favouritesOnly) const;

    bool load (const PresetInfo& p);
    bool loadIndex (int index);
    void next() { if (! presets.isEmpty()) loadIndex ((currentIndex + 1) % presets.size()); }
    void previous() { if (! presets.isEmpty()) loadIndex ((currentIndex - 1 + presets.size()) % presets.size()); }
    void initialise();   // "Init" sound

    juce::Result save();                                             // overwrite current user preset
    juce::Result saveAs (const juce::String& name, const juce::String& category);
    juce::Result rename (const PresetInfo& p, const juce::String& newName);
    juce::Result remove (const PresetInfo& p);
    juce::Result importFile (const juce::File& f);
    juce::Result exportCurrent (const juce::File& f) const;
    void setFavourite (const PresetInfo& p, bool fav);
    bool isFavourite (const PresetInfo& p) const { return favourites.count (p.key()) > 0; }

    // per-effect presets (only that effect's parameters)
    juce::Result saveEffectPreset (int fxIndex, const juce::String& name);
    juce::StringArray effectPresets (int fxIndex) const;
    bool loadEffectPreset (int fxIndex, const juce::String& name);

    juce::String currentPresetName() const { return currentName; }
    juce::String currentCategory() const { return currentCat; }
    int currentPresetIndex() const noexcept { return currentIndex; }
    bool currentIsUser() const noexcept { return currentIsUserPreset; }

    /** Captures all parameter values + extra state into a tree (used by save and morph). */
    juce::ValueTree captureState() const;
    void applyState (const juce::ValueTree& preset);

    // ---- randomiser ----
    enum class RandomScope { SelectedSource, AllSources, PhysicalOnly, Effects, Everything, GenerateNew };
    void randomise (RandomScope scope, int selectedSource, float intensity, const std::set<int>& lockedIdx);

    static juce::File userDirectory();

private:
    void setParam (const juce::String& id, float realValue);
    void loadFavourites(); void saveFavourites() const;
    juce::AudioProcessorValueTreeState& apvts;
    std::function<juce::ValueTree()> extraGetter;
    std::function<void (const juce::ValueTree&)> extraSetter;
    juce::Array<PresetInfo> presets;
    std::set<juce::String> favourites;
    juce::String currentName { "Init" }, currentCat { "Experimental" };
    juce::File currentFile;
    int currentIndex = -1;
    bool currentIsUserPreset = false;
    juce::Random random;
};
