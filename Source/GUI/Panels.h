// NATURA — hardware-style modules of the interface.
#pragma once
#include "Widgets.h"

//==============================================================================
/** Cream panel with darker title strip, screws and optional power switch. */
class PanelBase : public juce::Component
{
public:
    PanelBase (EditorContext& c, juce::String title, juce::Colour accent);
    void paint (juce::Graphics&) override;
    void setTitle (const juce::String& t) { title = t; repaint(); }
    void setAccent (juce::Colour c) { accent = c; repaint(); }
    void setHighlighted (bool h) { if (h != highlighted) { highlighted = h; repaint(); } }
    static constexpr int kHeader = 30;
protected:
    juce::Rectangle<int> body() const { return getLocalBounds().reduced (8, 0).withTrimmedTop (kHeader + 6).withTrimmedBottom (8); }
    void addPower (int paramIndex);
    void layoutPower();
    EditorContext& ctx;
    juce::String title;
    juce::Colour accent;
    bool highlighted = false;
    std::unique_ptr<ParamToggle> power;
    std::vector<std::unique_ptr<juce::Component>> owned;
    template <typename T> T* own (std::unique_ptr<T> c) { auto* p = c.get(); addAndMakeVisible (*p); owned.push_back (std::move (c)); return p; }

    // ---- pages (tabs in the title strip) keep modules uncluttered without removing any control ----
    void setupPages (const juce::StringArray& names, int tabWidth = 96);
    void addToPage (int page, juce::Component* c) { pages[(size_t) page].push_back (c); c->setVisible (page == currentPage); }
    virtual void showPage (int page);
    void layoutTabs();
    int currentPage = 0;
    std::vector<std::vector<juce::Component*>> pages;
    juce::OwnedArray<juce::TextButton> pageTabs;
    int pageTabWidth = 96;
};

/** Inset section ("ENVELOPE", "LFO" …) drawn inside a panel. */
class SectionBox final : public juce::Component
{
public:
    explicit SectionBox (juce::String t) : title (std::move (t)) { setInterceptsMouseClicks (false, true); }
    void paint (juce::Graphics& g) override;
    juce::Rectangle<int> inner() const { return getLocalBounds().reduced (6, 0).withTrimmedTop (20).withTrimmedBottom (4); }
    void setTitle (const juce::String& t) { title = t; repaint(); }
private:
    juce::String title;
};

//==============================================================================
class SourcePanel final : public PanelBase, private juce::Timer
{
public:
    SourcePanel (EditorContext& c, int sourceIndex);
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    int src;
    LcdLabel stage;
    std::vector<juce::Component*> heroControls, mainControls;   // 4 key physical parameters + level / pan / freq / reso
};

//==============================================================================
class DetailPanel final : public PanelBase, private juce::Timer
{
public:
    explicit DetailPanel (EditorContext& c);
    ~DetailPanel() override;
    void showSource (int s);
    void resized() override;
private:
    void timerCallback() override;
    int src = 0;
    SectionBox envBox { "ENVELOPE" }, lfoBox { "INDEPENDENT LFO" }, modBox { "ORGANIC MOD" }, hpfBox { "HIGH-PASS" }, routeBox { "ROUTING & SENDS" };
    SectionBox arpBox { "ARPEGGIATOR" }, behBox { "BEHAVIOUR ENGINE" };
    std::vector<ParamKnob*> knobs; std::vector<ParamChoice*> choices; std::vector<ParamToggle*> toggles;
    std::vector<int> knobLocal, choiceLocal, toggleLocal;   // local parameter offsets (pid::Src)
    std::vector<std::vector<juce::Component*>> physSets;     // all 10 physical controls of every source
    SectionBox physBox { "PHYSICAL MODEL" };
    void showPage (int page) override;
    class StageView;
    std::unique_ptr<StageView> stageView;
};

//==============================================================================
class SubPanel final : public PanelBase { public: explicit SubPanel (EditorContext&); void resized() override; private: std::vector<std::vector<juce::Component*>> combos, knobs; };
class NoisePanel final : public PanelBase { public: explicit NoisePanel (EditorContext&); void resized() override; private: std::vector<std::vector<juce::Component*>> combos, knobs; };

//==============================================================================
class FxCell final : public juce::Component
{
public:
    FxCell (EditorContext& c, int fxIndex, std::function<void (int, int)> move);
    void paint (juce::Graphics&) override;
    void resized() override;
    int fx;
private:
    EditorContext& ctx;
    std::unique_ptr<ParamToggle> power;
    juce::TextButton left { "<" }, right { ">" }, presetBtn { "P" }, pageBtn { "1/2" };
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<bool> wide;
    std::vector<int> pageOf;    // controls split into pages of <= 5 cells
    int page = 0, numPages = 1;
    void updatePage();
    std::function<void (int, int)> moveFn;
};

class FxSection final : public PanelBase, private juce::Timer
{
public:
    explicit FxSection (EditorContext& c);
    void resized() override;
private:
    void timerCallback() override;
    void move (int fxIndex, int dir);
    std::vector<std::unique_ptr<FxCell>> cells;
    std::unique_ptr<ParamChoice> routing;
    LcdLabel chain;
};

//==============================================================================
class Workbench final : public PanelBase
{
public:
    explicit Workbench (EditorContext& c);
    void resized() override;
private:
    void showPage (int p);
    juce::OwnedArray<juce::TextButton> tabs;
    juce::OwnedArray<juce::Component> pages;
    int page = 0;
};

//==============================================================================
class SpectrumDisplay final : public juce::Component, private juce::Timer
{
public:
    explicit SpectrumDisplay (EditorContext& c);
    void paint (juce::Graphics&) override;
    void setInfo (const juce::String& name, const juce::String& value) { infoName = name; infoValue = value; infoTime = juce::Time::getMillisecondCounter(); }
private:
    void timerCallback() override;
    EditorContext& ctx;
    juce::dsp::FFT fft { 11 };
    juce::dsp::WindowingFunction<float> window { 2048, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> fifo, fftData, spectrum;
    int fifoPos = 0;
    float meterL = 0, meterR = 0, peakHold = 0;
    juce::String infoName { "NATURA" }, infoValue { "procedural nature synthesis" };
    juce::uint32 infoTime = 0;
};

//==============================================================================
class HeaderBar final : public juce::Component, private juce::Timer
{
public:
    explicit HeaderBar (EditorContext& c, std::function<void (float)> setZoom);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setInfo (const juce::String& n, const juce::String& v) { info.setText (v, n); }
    void setZoomIndex (int i) { zoom.setSelectedItemIndex (i, juce::dontSendNotification); }
private:
    void timerCallback() override;
    void showPresetMenu();
    void showRandomMenu();
    void refreshPresetName();
    EditorContext& ctx;
    juce::TextButton prev { "<" }, next { ">" }, presetName, menu { "PRESETS" }, fav { "*" };
    juce::TextEditor search;
    juce::TextButton randomBtn { "RANDOMIZE" }, morphA { "A" }, morphB { "B" };
    std::unique_ptr<ParamKnob> randomAmt, morph, natural, cinematic, master;
    LcdLabel info;
    juce::ComboBox zoom;
    std::function<void (float)> zoomFn;
    std::unique_ptr<juce::FileChooser> chooser;
};
