#include "PresetManager.h"
#include "FactoryPresets.h"
#include "../Core/Parameters.h"

namespace
{
const juce::Identifier kPresetTag ("NATURA_PRESET");
const juce::Identifier kParamsTag ("PARAMS");
const juce::Identifier kExtraTag ("EXTRA");
const juce::Identifier kEffectTag ("NATURA_FX_PRESET");
const char* kExt = ".natpreset";
}

const juce::StringArray& PresetManager::categories()
{
    static const juce::StringArray c { "Birds & Wings", "Animals", "Human Foley", "Insects", "Water", "Wind", "Earth & Vegetation",
                                       "Organic Textures", "Cinematic Drones", "Cinematic Impacts", "Sci-Fi", "Horror", "Experimental",
                                       "Hybrid Sound Design" };
    return c;
}

juce::File PresetManager::userDirectory()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                 .getChildFile ("fiftyONE3").getChildFile ("NATURA").getChildFile ("Presets");
    d.createDirectory();
    return d;
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, std::function<juce::ValueTree()> g, std::function<void (const juce::ValueTree&)> st)
    : apvts (s), extraGetter (std::move (g)), extraSetter (std::move (st))
{
    loadFavourites();
    refresh();
}

void PresetManager::refresh()
{
    presets.clearQuick();
    const auto& fac = factoryPresets();
    for (int i = 0; i < (int) fac.size() && i < kFactorySlots; ++i)
    {
        PresetInfo p; p.name = fac[(size_t) i].name; p.category = fac[(size_t) i].category; p.factory = true; p.factoryIndex = i;
        p.favourite = isFavourite (p);
        presets.add (p);
    }
    auto files = userDirectory().getChildFile ("User").findChildFiles (juce::File::findFiles, true, juce::String ("*") + kExt);
    files.sort();
    int count = 0;
    for (auto& f : files)
    {
        if (count >= kUserSlots) break;
        if (auto xml = juce::XmlDocument::parse (f))
        {
            PresetInfo p; p.factory = false; p.file = f;
            p.name = xml->getStringAttribute ("name", f.getFileNameWithoutExtension());
            p.category = xml->getStringAttribute ("category", "Experimental");
            p.favourite = isFavourite (p);
            presets.add (p); ++count;
        }
    }
}

juce::Array<PresetInfo> PresetManager::search (const juce::String& text, const juce::String& category, bool favOnly) const
{
    juce::Array<PresetInfo> out;
    for (const auto& p : presets)
    {
        if (category.isNotEmpty() && p.category != category) continue;
        if (favOnly && ! isFavourite (p)) continue;
        if (text.isNotEmpty() && ! p.name.containsIgnoreCase (text) && ! p.category.containsIgnoreCase (text)) continue;
        out.add (p);
    }
    return out;
}

void PresetManager::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float norm = p->convertTo0to1 (realValue);
        p->beginChangeGesture(); p->setValueNotifyingHost (norm); p->endChangeGesture();
    }
}

void PresetManager::initialise()
{
    const auto& reg = natura::ParamRegistry::get();
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (d.hidden()) continue;
        setParam (d.id, d.defV);
    }
    if (extraSetter) extraSetter (juce::ValueTree (kExtraTag));
    currentName = "Init"; currentCat = "Experimental"; currentIndex = -1; currentIsUserPreset = false; currentFile = juce::File();
}

bool PresetManager::load (const PresetInfo& p)
{
    if (p.factory)
    {
        const auto& fac = factoryPresets();
        if (p.factoryIndex < 0 || p.factoryIndex >= (int) fac.size()) return false;
        initialise();
        for (const auto& [id, value] : fac[(size_t) p.factoryIndex].values) setParam (id, value);
        currentIsUserPreset = false; currentFile = juce::File();
    }
    else
    {
        auto xml = juce::XmlDocument::parse (p.file);
        if (xml == nullptr || ! xml->hasTagName (kPresetTag.toString())) return false;
        applyState (juce::ValueTree::fromXml (*xml));
        currentIsUserPreset = true; currentFile = p.file;
    }
    currentName = p.name; currentCat = p.category;
    for (int i = 0; i < presets.size(); ++i) if (presets.getReference (i).key() == p.key()) currentIndex = i;
    return true;
}

bool PresetManager::loadIndex (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size())) return false;
    return load (presets.getReference (index));
}

juce::ValueTree PresetManager::captureState() const
{
    juce::ValueTree t (kPresetTag);
    t.setProperty ("name", currentName, nullptr);
    t.setProperty ("category", currentCat, nullptr);
    t.setProperty ("version", 1, nullptr);
    juce::ValueTree params (kParamsTag);
    const auto& reg = natura::ParamRegistry::get();
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (d.hidden()) continue;
        if (auto* p = apvts.getParameter (d.id))
            params.setProperty (juce::Identifier (d.id), p->convertFrom0to1 (p->getValue()), nullptr);
    }
    t.appendChild (params, nullptr);
    if (extraGetter) t.appendChild (extraGetter(), nullptr);
    return t;
}

void PresetManager::applyState (const juce::ValueTree& preset)
{
    const auto params = preset.getChildWithName (kParamsTag);
    const auto& reg = natura::ParamRegistry::get();
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (d.hidden()) continue;
        const juce::Identifier id (d.id);
        setParam (d.id, params.hasProperty (id) ? (float) params.getProperty (id) : d.defV);   // missing → default (forward compatible)
    }
    if (extraSetter) extraSetter (preset.getChildWithName (kExtraTag));
}

juce::Result PresetManager::saveAs (const juce::String& name, const juce::String& category)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return juce::Result::fail ("Please enter a preset name.");
    int userCount = 0; for (auto& p : presets) userCount += p.factory ? 0 : 1;
    auto dir = userDirectory().getChildFile ("User").getChildFile (juce::File::createLegalFileName (category));
    dir.createDirectory();
    auto file = dir.getChildFile (clean + kExt);
    if (! file.existsAsFile() && userCount >= kUserSlots) return juce::Result::fail ("All 500 user preset slots are in use.");
    currentName = name.trim(); currentCat = category;
    auto state = captureState();
    if (auto xml = state.createXml(); xml == nullptr || ! xml->writeTo (file)) return juce::Result::fail ("Could not write " + file.getFullPathName());
    currentFile = file; currentIsUserPreset = true;
    refresh();
    for (int i = 0; i < presets.size(); ++i) if (presets.getReference (i).file == file) currentIndex = i;
    return juce::Result::ok();
}

juce::Result PresetManager::save()
{
    if (! currentIsUserPreset || ! currentFile.existsAsFile()) return saveAs (currentName == "Init" ? "New Preset" : currentName, currentCat);
    auto state = captureState();
    if (auto xml = state.createXml(); xml == nullptr || ! xml->writeTo (currentFile)) return juce::Result::fail ("Could not write preset.");
    return juce::Result::ok();
}

juce::Result PresetManager::rename (const PresetInfo& p, const juce::String& newName)
{
    if (p.factory) return juce::Result::fail ("Factory presets cannot be renamed. Use Save As.");
    auto xml = juce::XmlDocument::parse (p.file);
    if (xml == nullptr) return juce::Result::fail ("Preset file unreadable.");
    xml->setAttribute ("name", newName.trim());
    auto target = p.file.getSiblingFile (juce::File::createLegalFileName (newName.trim()) + kExt);
    if (target.existsAsFile() && target != p.file) return juce::Result::fail ("A preset with this name already exists.");
    if (! xml->writeTo (target)) return juce::Result::fail ("Could not write preset.");
    if (target != p.file) p.file.deleteFile();
    const bool wasCurrent = p.file == currentFile;
    if (wasCurrent) { currentFile = target; currentName = newName.trim(); }
    if (favourites.erase (p.key()) > 0) { PresetInfo q = p; q.name = newName.trim(); favourites.insert (q.key()); saveFavourites(); }
    refresh();
    return juce::Result::ok();
}

juce::Result PresetManager::remove (const PresetInfo& p)
{
    if (p.factory) return juce::Result::fail ("Factory presets cannot be deleted.");
    if (! p.file.moveToTrash() && ! p.file.deleteFile()) return juce::Result::fail ("Could not delete preset.");
    favourites.erase (p.key()); saveFavourites();
    if (p.file == currentFile) { currentFile = juce::File(); currentIsUserPreset = false; }
    refresh();
    return juce::Result::ok();
}

juce::Result PresetManager::importFile (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName (kPresetTag.toString())) return juce::Result::fail ("Not a NATURA preset.");
    const auto cat = xml->getStringAttribute ("category", "Experimental");
    auto dir = userDirectory().getChildFile ("User").getChildFile (juce::File::createLegalFileName (cat));
    dir.createDirectory();
    auto target = dir.getNonexistentChildFile (f.getFileNameWithoutExtension(), kExt, false);
    if (! f.copyFileTo (target)) return juce::Result::fail ("Import failed.");
    refresh();
    return juce::Result::ok();
}

juce::Result PresetManager::exportCurrent (const juce::File& f) const
{
    auto xml = captureState().createXml();
    if (xml == nullptr || ! xml->writeTo (f.withFileExtension (kExt))) return juce::Result::fail ("Export failed.");
    return juce::Result::ok();
}

void PresetManager::setFavourite (const PresetInfo& p, bool fav)
{
    if (fav) favourites.insert (p.key()); else favourites.erase (p.key());
    saveFavourites();
    for (auto& q : presets) if (q.key() == p.key()) q.favourite = fav;
}

void PresetManager::loadFavourites()
{
    favourites.clear();
    if (auto xml = juce::XmlDocument::parse (userDirectory().getChildFile ("favourites.xml")))
        for (auto* e : xml->getChildIterator()) favourites.insert (e->getStringAttribute ("key"));
}

void PresetManager::saveFavourites() const
{
    juce::XmlElement root ("FAVOURITES");
    for (auto& k : favourites) root.createNewChildElement ("F")->setAttribute ("key", k);
    root.writeTo (userDirectory().getChildFile ("favourites.xml"));
}

//==============================================================================
juce::Result PresetManager::saveEffectPreset (int fxIndex, const juce::String& name)
{
    const juce::String prefix = juce::String ("fx_") + natura::kEffectInfo[fxIndex].key + "_";
    juce::XmlElement root (kEffectTag.toString());
    root.setAttribute ("effect", natura::kEffectInfo[fxIndex].key);
    root.setAttribute ("name", name);
    const auto& reg = natura::ParamRegistry::get();
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (d.hidden() || ! juce::String (d.id).startsWith (prefix)) continue;
        if (auto* p = apvts.getParameter (d.id)) root.setAttribute (juce::String (d.id), p->convertFrom0to1 (p->getValue()));
    }
    auto dir = userDirectory().getChildFile ("Effects").getChildFile (natura::kEffectInfo[fxIndex].key);
    dir.createDirectory();
    return root.writeTo (dir.getChildFile (juce::File::createLegalFileName (name) + ".natfx")) ? juce::Result::ok() : juce::Result::fail ("Could not write effect preset.");
}

juce::StringArray PresetManager::effectPresets (int fxIndex) const
{
    juce::StringArray names;
    for (auto& f : userDirectory().getChildFile ("Effects").getChildFile (natura::kEffectInfo[fxIndex].key).findChildFiles (juce::File::findFiles, false, "*.natfx"))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

bool PresetManager::loadEffectPreset (int fxIndex, const juce::String& name)
{
    auto f = userDirectory().getChildFile ("Effects").getChildFile (natura::kEffectInfo[fxIndex].key).getChildFile (name + ".natfx");
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    for (int a = 0; a < xml->getNumAttributes(); ++a)
    {
        const auto id = xml->getAttributeName (a);
        if (id.startsWith ("fx_")) setParam (id, (float) xml->getDoubleAttribute (id));
    }
    return true;
}

//==============================================================================
void PresetManager::randomise (RandomScope scope, int selected, float intensity, const std::set<int>& lockedIdx)
{
    using namespace natura;
    const auto& reg = ParamRegistry::get();
    intensity = juce::jlimit (0.0f, 1.0f, intensity);
    auto inScope = [&] (int i)
    {
        const auto& d = reg.def (i);
        if (d.hidden() || lockedIdx.count (i) > 0) return false;
        if (d.group == GroupGlobal || d.group == GroupMatrix || d.group == GroupMotion) return scope == RandomScope::Everything && d.group == GroupGlobal
                                                                                              && i != pid::global (pid::MasterVolume) && i != pid::global (pid::PresetMorph)
                                                                                              && i != pid::global (pid::RandomIntensity) && i != pid::global (pid::PitchBendRange);
        const bool isSource = i >= pid::kSrcBase && i < pid::kSubBase;
        const int s = isSource ? (i - pid::kSrcBase) / pid::SrcCount : -1;
        const int local = isSource ? (i - pid::kSrcBase) % pid::SrcCount : -1;
        if (isSource && local == pid::SOn && scope != RandomScope::GenerateNew) return false;   // keep enabled sources
        if (isSource && (local == pid::SOutput)) return false;
        switch (scope)
        {
            case RandomScope::SelectedSource: return isSource && s == selected;
            case RandomScope::AllSources:     return isSource;
            case RandomScope::PhysicalOnly:   return d.group == GroupSourcePhysical;
            case RandomScope::Effects:        return d.group == GroupEffect;
            case RandomScope::Everything:
            case RandomScope::GenerateNew:    return true;
        }
        return false;
    };
    for (int i = 0; i < reg.size(); ++i)
    {
        if (! inScope (i)) continue;
        const auto& d = reg.def (i);
        auto* p = apvts.getParameter (d.id);
        if (p == nullptr) continue;
        const float cur = p->getValue();
        float next = cur;
        if (d.kind == ParamKind::Float) next = cur + intensity * (random.nextFloat() - cur);
        else if (random.nextFloat() < intensity * (d.kind == ParamKind::Bool ? 0.5f : 0.7f))
            next = d.kind == ParamKind::Bool ? (cur > 0.5f ? 0.0f : 1.0f) : (float) random.nextInt (d.numChoices()) / (float) std::max (1, d.numChoices() - 1);
        p->beginChangeGesture(); p->setValueNotifyingHost (next); p->endChangeGesture();
    }
    if (scope == RandomScope::GenerateNew)
    {   // guarantee an audible, balanced combination: 1–3 sources on, sane levels, effects mostly subtle
        int on = 0;
        for (int s = 0; s < kNumSources; ++s) on += apvts.getParameter (reg.def (pid::src (s, pid::SOn)).id)->getValue() > 0.5f ? 1 : 0;
        if (on == 0) setParam (reg.def (pid::src (random.nextInt (kNumSources), pid::SOn)).id, 1.0f);
        setParam ("master_volume", -6.0f);
        currentName = "Generated"; currentCat = "Experimental"; currentIsUserPreset = false; currentIndex = -1;
    }
}
