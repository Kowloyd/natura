#include "Panels.h"

using namespace natura;

namespace
{
juce::String shortLabel (juce::String n)
{
    static const std::pair<const char*, const char*> rep[] = {
        { "Movement Irregularity", "Irregular" }, { "Movement Speed", "Speed" }, { "Aerodynamic Noise", "Aero Noise" },
        { "Wing Flexibility", "Flex" }, { "Feather Density", "Feathers" }, { "Flight Intensity", "Intensity" },
        { "Air Resistance", "Air Resist" }, { "Body Resonance", "Body Res" }, { "Wing Asymmetry", "Asymmetry" },
        { "Flapping Rate", "Flap Rate" }, { "Jump Probability", "Jump" }, { "Step Frequency", "Step Freq" },
        { "Buzz Harmonics", "Harmonics" }, { "Swarm Density", "Swarm" }, { "Organic Texture", "Texture" },
        { "Surface Impact", "Impact" }, { "Stereo Spread", "Spread" }, { "Whistle Pitch", "Whis.Pitch" },
        { "Whistle Focus", "Focus" }, { "Atmos Movement", "Movement" }, { "Air Pressure", "Pressure" },
        { "Body Impacts", "Impacts" }, { "Shoe Hardness", "Shoe" }, { "Body Weight", "Weight" }, { "Body Mass", "Mass" },
        { "Impact Force", "Impact" }, { "Body Movement", "Body Move" }, { "Flight Speed", "Speed" } };
    for (auto& [a, b] : rep) if (n == a) return b;
    return n;
}
juce::String localName (int index)
{
    const auto& d = ParamRegistry::get().def (index);
    juce::String n (d.name);
    // strip module prefix ("Birds ", "Sub ", "Noise " …)
    for (int s = 0; s < kNumSources; ++s) if (n.startsWith (juce::String (kSourceInfo[s].shortName) + " ")) return shortLabel (n.fromFirstOccurrenceOf (" ", false, false));
    for (auto* p : { "Sub ", "Noise ", "Sample " }) if (n.startsWith (p)) return n.fromFirstOccurrenceOf (" ", false, false);
    return n;
}
std::unique_ptr<juce::Component> makeControl (EditorContext& ctx, int index, juce::Colour accent, juce::String label = {})
{
    const auto& d = ParamRegistry::get().def (index);
    if (label.isEmpty()) label = localName (index);
    switch (d.kind)
    {
        case ParamKind::Choice: return std::make_unique<ParamChoice> (ctx, index, label);
        case ParamKind::Bool:   return std::make_unique<ParamToggle> (ctx, index, label, ParamToggle::Style::Bat);
        default:                return std::make_unique<ParamKnob> (ctx, index, label, accent);
    }
}
}

//==============================================================================
PanelBase::PanelBase (EditorContext& c, juce::String t, juce::Colour a) : ctx (c), title (std::move (t)), accent (a)
{
    getProperties().set ("panel", true);
}

void PanelBase::addPower (int paramIndex)
{
    power = std::make_unique<ParamToggle> (ctx, paramIndex, "", ParamToggle::Style::Led);
    addAndMakeVisible (*power);
}

void PanelBase::layoutPower() { if (power) power->setBounds (5, 4, 22, 22); }

void PanelBase::setupPages (const juce::StringArray& names, int tabWidth)
{
    pageTabWidth = tabWidth;
    pages.assign ((size_t) names.size(), {});
    for (int i = 0; i < names.size(); ++i)
    {
        auto* t = pageTabs.add (new juce::TextButton (names[i]));
        t->onClick = [this, i] { showPage (i); };
        addAndMakeVisible (t);
    }
    showPage (0);
}

void PanelBase::showPage (int page)
{
    currentPage = page;
    for (size_t p = 0; p < pages.size(); ++p) for (auto* c : pages[p]) c->setVisible ((int) p == page);
    for (int i = 0; i < pageTabs.size(); ++i) pageTabs[i]->setToggleState (i == page, juce::dontSendNotification);
    resized();
}

void PanelBase::layoutTabs()
{
    int x = getWidth() - 8 - pageTabs.size() * pageTabWidth;
    for (auto* t : pageTabs) { t->setBounds (x + 2, 4, pageTabWidth - 4, 22); x += pageTabWidth; }
}

void PanelBase::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (ui::col::cream, 0, r.getY(), ui::col::creamLow, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r, 6.0f); g.reduceClipRegion (clip);
        auto h = r.withHeight ((float) kHeader);
        g.setGradientFill (juce::ColourGradient (ui::col::header.brighter (0.06f), 0, h.getY(), ui::col::header, 0, h.getBottom(), false));
        g.fillRect (h);
        g.setColour (accent); g.fillRect (h.withY (h.getBottom()).withHeight (2.0f));
    }
    g.setColour (highlighted ? accent : ui::col::panelEdge);
    g.drawRoundedRectangle (r, 6.0f, highlighted ? 1.8f : 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawLine (r.getX() + 6, r.getY() + 1, r.getRight() - 6, r.getY() + 1, 0.8f);

    g.setColour (ui::col::headerText);
    g.setFont (ui::titleFont (14.0f).withExtraKerningFactor (0.08f));
    const int tx = power ? 34 : 12;
    const int tabsW = pageTabs.size() * pageTabWidth + 12;
    g.drawFittedText (title, tx, 0, getWidth() - tx - tabsW, kHeader, juce::Justification::centredLeft, 1, 0.7f);
}

void SectionBox::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (ui::col::section); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (ui::col::panelEdge.withAlpha (0.8f)); g.drawRoundedRectangle (r, 4.0f, 0.9f);
    g.setColour (juce::Colours::black.withAlpha (0.06f)); g.drawLine (r.getX() + 4, r.getY() + 1.5f, r.getRight() - 4, r.getY() + 1.5f, 1.0f);
    const float tw = juce::GlyphArrangement::getStringWidth (ui::bodyFont (10.0f, true), title) + 14.0f;
    ui::drawTag (g, { 6.0f, 4.0f, tw, 14.0f }, title, ui::col::ink);
}

//==============================================================================
SourcePanel::SourcePanel (EditorContext& c, int s)
    : PanelBase (c, juce::String::formatted ("%02d  ", s + 1) + kSourceInfo[s].title, ui::col::sourceAccent (s)), src (s)
{
    addPower (pid::src (s, pid::SOn));
    addAndMakeVisible (stage);
    stage.setJustification (juce::Justification::centred);
    // the four most characteristic physical parameters of each engine (all ten live in the detail panel)
    static const int hero[kNumSources][4] { { 0, 1, 6, 8 }, { 0, 1, 5, 3 }, { 0, 3, 5, 6 }, { 0, 3, 5, 6 },
                                            { 0, 1, 2, 3 }, { 0, 1, 3, 4 }, { 0, 1, 6, 7 }, { 0, 1, 2, 3 } };
    for (int k : hero[s]) heroControls.push_back (own (makeControl (ctx, pid::phys (s, k), accent)));
    static const int mainParams[4] { pid::SLevel, pid::SPan, pid::SFrequency, pid::SResonance };
    static const char* const mainLabels[4] { "Level", "Pan", "Freq", "Reso" };
    for (int k = 0; k < 4; ++k)
        mainControls.push_back (own (std::make_unique<ParamKnob> (ctx, pid::src (s, mainParams[k]), mainLabels[k], accent.darker (0.1f))));
    startTimerHz (10);
}

void SourcePanel::resized()
{
    layoutPower();
    auto b = body();
    stage.setBounds (b.removeFromTop (24).reduced (10, 0));
    b.removeFromTop (6);
    auto mainRow = b.removeFromBottom (58);
    b.removeFromBottom (6);
    // 2 × 2 grid of large controls
    const int cw = b.getWidth() / 2, ch = b.getHeight() / 2;
    for (int i = 0; i < 4; ++i)
    {
        auto cell = juce::Rectangle<int> (b.getX() + (i % 2) * cw, b.getY() + (i / 2) * ch, cw, ch).reduced (4, 2);
        if (dynamic_cast<ParamChoice*> (heroControls[(size_t) i]) != nullptr) cell = cell.withSizeKeepingCentre (cell.getWidth(), 44);
        heroControls[(size_t) i]->setBounds (cell);
    }
    flowLayout (mainRow, mainControls, b.getWidth() / 4, 58);
}

void SourcePanel::mouseUp (const juce::MouseEvent& e)
{
    if (e.y < kHeader && e.x > 30 && ctx.selectSource) ctx.selectSource (src);
}

void SourcePanel::timerCallback()
{
    auto& m = ctx.proc.engine().source (src);
    const int st = m.guiStage.load(), v = m.guiVoices.load();
    const auto tab = behaviourTableFor (src);
    const juce::String name = (st >= 0 && st < tab.count) ? juce::String (tab.stages[st].name) : juce::String (v > 0 ? "ACTIVE" : "IDLE");
    stage.setText (name + (v > 0 ? "   " + juce::String (v) + "v" : juce::String()));
    setHighlighted (ctx.selectedSource == src);
}

//==============================================================================
class DetailPanel::StageView final : public juce::Component
{
public:
    int src = 0; int stage = -1; float progress = 0;
    void paint (juce::Graphics& g) override
    {
        ui::drawDisplayBackground (g, getLocalBounds().toFloat(), 4.0f);
        const auto tab = behaviourTableFor (src);
        auto r = getLocalBounds().reduced (8, 5);
        const float w = (float) r.getWidth() / (float) std::max (1, tab.count);
        for (int i = 0; i < tab.count; ++i)
        {
            auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, (float) r.getY(), w - 4.0f, (float) r.getHeight());
            const bool cur = i == stage;
            g.setColour (cur ? ui::col::lcdAccent.withAlpha (0.18f) : juce::Colours::white.withAlpha (0.03f));
            g.fillRoundedRectangle (cell, 2.0f);
            if (cur) { g.setColour (ui::col::lcdAccent.withAlpha (0.55f)); g.fillRect (cell.withTop (cell.getBottom() - 3.0f).withWidth (cell.getWidth() * progress)); }
            g.setColour (cur ? ui::col::lcdAccent : ui::col::lcdDim);
            g.setFont (ui::lcdFont (11.0f));
            g.drawFittedText (tab.stages[i].name, cell.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.6f);
            if (i + 1 < tab.count) { g.setColour (ui::col::lcdDim); g.drawText (">", (int) (cell.getRight() - 2), (int) cell.getY(), 6, (int) cell.getHeight(), juce::Justification::centred); }
        }
    }
};

DetailPanel::DetailPanel (EditorContext& c) : PanelBase (c, "", ui::col::sourceAccent (0))
{
    for (auto* s : { &envBox, &lfoBox, &modBox, &hpfBox, &routeBox, &arpBox, &behBox }) addAndMakeVisible (*s);
    auto knob = [this] (int local, const char* l) { auto* k = own (std::make_unique<ParamKnob> (ctx, pid::src (0, local), l, accent)); knobs.push_back (k); knobLocal.push_back (local); return k; };
    auto choice = [this] (int local, const char* l) { auto* k = own (std::make_unique<ParamChoice> (ctx, pid::src (0, local), l)); choices.push_back (k); choiceLocal.push_back (local); return k; };
    auto toggle = [this] (int local, const char* l, ParamToggle::Style st) { auto* k = own (std::make_unique<ParamToggle> (ctx, pid::src (0, local), l, st)); toggles.push_back (k); toggleLocal.push_back (local); return k; };
    using namespace pid;
    knob (SAttack, "Attack"); knob (SDecay, "Decay"); knob (SSustain, "Sustain"); knob (SRelease, "Release");             // 0-3
    knob (SLfoRate, "Rate"); knob (SLfoDepth, "Depth"); knob (SLfoPhase, "Phase"); knob (SLfoFade, "Fade In");           // 4-7
    knob (SModAmount, "Amount"); knob (SModRate, "Rate");                                                                // 8-9
    knob (SHpfCutoff, "Cutoff"); knob (SHpfRes, "Reso");                                                                 // 10-11
    knob (SFxSend, "FX Send"); knob (SSpaceSend, "Space");                                                               // 12-13
    knob (SArpRate, "Rate"); knob (SArpGate, "Gate"); knob (SArpSwing, "Swing"); knob (SArpOctaves, "Octaves"); knob (SArpSteps, "Steps"); // 14-18
    knob (SBehSpeed, "Speed"); knob (SBehIntensity, "Intensity"); knob (SBehDuration, "Duration"); knob (SBehRandom, "Random");
    knob (SBehVariation, "Variation"); knob (SBehTransition, "Transition");                                              // 19-24
    choice (SLfoShape, "Shape"); choice (SLfoDivision, "Division"); choice (SLfoDest, "Destination");                   // 0-2
    choice (SOutput, "Output");                                                                                          // 3
    choice (SArpMode, "Mode"); choice (SArpDivision, "Division"); choice (SArpTarget, "Target");                         // 4-6
    choice (SBehMode, "Mode"); choice (SBehSequence, "Sequence"); choice (SBehTrigger, "Trigger");                      // 7-9
    toggle (SLfoSync, "SYNC", ParamToggle::Style::Bat);                                                                  // 0
    toggle (SArpOn, "", ParamToggle::Style::Led); toggle (SArpSync, "SYNC", ParamToggle::Style::Bat); toggle (SArpHold, "HOLD", ParamToggle::Style::Bat); // 1-3
    stageView = std::make_unique<StageView>(); addAndMakeVisible (*stageView);
    addAndMakeVisible (physBox); physBox.toBack();
    for (int s = 0; s < kNumSources; ++s)
    {
        physSets.emplace_back();
        for (int k = 0; k < kNumPhys; ++k)
        {
            auto* comp = own (makeControl (ctx, pid::phys (s, k), ui::col::sourceAccent (s)));
            comp->setVisible (false);
            physSets.back().push_back (comp);
        }
    }
    setupPages ({ "PHYSICAL MODEL", "ENV / LFO / FILTER", "ARP / BEHAVIOUR" }, 150);
    addToPage (0, &physBox);
    for (auto* b : { &envBox, &lfoBox, &modBox, &hpfBox, &routeBox }) addToPage (1, b);
    for (auto* b : { &arpBox, &behBox }) addToPage (2, b);
    for (size_t i = 0; i < knobs.size(); ++i) addToPage (i < 14 ? 1 : 2, knobs[i]);
    for (size_t i = 0; i < choices.size(); ++i) addToPage (i < 4 ? 1 : 2, choices[i]);
    for (size_t i = 0; i < toggles.size(); ++i) addToPage (i < 1 ? 1 : 2, toggles[i]);
    addToPage (2, stageView.get());
    showSource (0);
    startTimerHz (15);
}

void DetailPanel::showPage (int page)
{
    PanelBase::showPage (page);
    for (int s = 0; s < (int) physSets.size(); ++s)
        for (auto* c : physSets[(size_t) s]) c->setVisible (page == 0 && s == src);
}

DetailPanel::~DetailPanel() = default;

void DetailPanel::showSource (int s)
{
    src = s;
    accent = ui::col::sourceAccent (s);
    setTitle (juce::String::formatted ("SOURCE %02d  |  ", s + 1) + kSourceInfo[s].title + "  |  DETAIL");
    for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->rebind (pid::src (s, knobLocal[i]), accent);
    for (size_t i = 0; i < choices.size(); ++i) choices[i]->rebind (pid::src (s, choiceLocal[i]));
    for (size_t i = 0; i < toggles.size(); ++i) toggles[i]->rebind (pid::src (s, toggleLocal[i]));
    stageView->src = s;
    showPage (currentPage);
    repaint();
}

void DetailPanel::resized()
{
    layoutTabs();
    auto b = body().withTrimmedLeft (8).withTrimmedRight (8);
    auto rowA = b, rowB = b;
    physBox.setBounds (b);
    if (! physSets.empty())
    {
        auto r = physBox.getBounds().reduced (10, 0).withTrimmedTop (30);
        const int cw = r.getWidth() / kNumPhys;
        auto row = r.withSizeKeepingCentre (r.getWidth(), 118);
        for (auto& set : physSets)
            for (int k = 0; k < kNumPhys; ++k)
            {
                auto cell = juce::Rectangle<int> (row.getX() + k * cw, row.getY(), cw, row.getHeight()).reduced (6, 0);
                if (dynamic_cast<ParamChoice*> (set[(size_t) k]) != nullptr) cell = cell.withSizeKeepingCentre (cell.getWidth(), 44);
                set[(size_t) k]->setBounds (cell);
            }
    }
    const int gap = 8;
    auto take = [&] (juce::Rectangle<int>& row, int w) { auto r = row.removeFromLeft (w); row.removeFromLeft (gap); return r; };
    envBox.setBounds (take (rowA, 244)); lfoBox.setBounds (take (rowA, 330)); modBox.setBounds (take (rowA, 126));
    hpfBox.setBounds (take (rowA, 126)); routeBox.setBounds (rowA);
    arpBox.setBounds (take (rowB, 480)); behBox.setBounds (rowB);

    auto cells = [] (juce::Rectangle<int> r, std::vector<juce::Component*> items, int w, int h) { flowLayout (r, items, w, h); };
    const int kw = 58, kh = 70;
    cells (envBox.getBounds().reduced (6, 0).withTrimmedTop (20), { knobs[0], knobs[1], knobs[2], knobs[3] }, kw, kh);
    {
        auto r = lfoBox.getBounds().reduced (6, 0).withTrimmedTop (20);
        auto left = r.removeFromLeft (110);
        choices[0]->setBounds (left.removeFromTop (38)); left.removeFromTop (2);
        choices[2]->setBounds (left.removeFromTop (38));
        auto mid = r.removeFromLeft (92);
        toggles[0]->setBounds (mid.removeFromTop (38).withSizeKeepingCentre (40, 38)); mid.removeFromTop (2);
        choices[1]->setBounds (mid.removeFromTop (38).reduced (2, 0));
        flowLayout (r, { knobs[4], knobs[5], knobs[6], knobs[7] }, 58, 70);
    }
    cells (modBox.getBounds().reduced (6, 0).withTrimmedTop (20), { knobs[8], knobs[9] }, kw, kh);
    cells (hpfBox.getBounds().reduced (6, 0).withTrimmedTop (20), { knobs[10], knobs[11] }, kw, kh);
    {
        auto r = routeBox.getBounds().reduced (6, 0).withTrimmedTop (20);
        choices[3]->setBounds (r.removeFromTop (38).reduced (4, 0));
        flowLayout (r, { knobs[12], knobs[13] }, kw, kh);
    }
    {
        auto r = arpBox.getBounds().reduced (6, 0).withTrimmedTop (20);
        auto left = r.removeFromLeft (150);
        auto top = left.removeFromTop (38);
        toggles[1]->setBounds (top.removeFromLeft (30).withSizeKeepingCentre (26, 26));
        choices[4]->setBounds (top.reduced (2, 0));
        left.removeFromTop (2);
        auto bot = left.removeFromTop (40);
        toggles[2]->setBounds (bot.removeFromLeft (48)); toggles[3]->setBounds (bot.removeFromLeft (48));
        auto right = r.removeFromRight (104);
        choices[5]->setBounds (right.removeFromTop (38)); right.removeFromTop (2); choices[6]->setBounds (right.removeFromTop (38));
        flowLayout (r, { knobs[14], knobs[15], knobs[16], knobs[17], knobs[18] }, 64, 74);
    }
    {
        auto r = behBox.getBounds().reduced (6, 0).withTrimmedTop (22);
        auto left = r.removeFromLeft (128);
        for (int ci : { 7, 9, 8 }) { choices[(size_t) ci]->setBounds (left.removeFromTop (40)); left.removeFromTop (4); }
        r.removeFromLeft (8);
        flowLayout (r.removeFromTop (kh), { knobs[19], knobs[20], knobs[21], knobs[22], knobs[23], knobs[24] }, 64, kh);
        r.removeFromTop (18);
        stageView->setBounds (r.removeFromTop (44));
    }
}

void DetailPanel::timerCallback()
{
    auto& m = ctx.proc.engine().source (src);
    const int st = m.guiStage.load(); const float pr = m.guiProgress.load();
    if (st != stageView->stage || std::abs (pr - stageView->progress) > 0.01f) { stageView->stage = st; stageView->progress = pr; stageView->repaint(); }
}

//==============================================================================
SubPanel::SubPanel (EditorContext& c) : PanelBase (c, "SUB OSC", ui::col::sub)
{
    using namespace pid;
    addPower (sub (SubOn));
    setupPages ({ "MAIN", "ENV / LFO" }, 84);
    const std::vector<std::vector<int>> cm { { SubWave, SubOctave, SubOutput }, { SubLfoShape, SubLfoDest } };
    const std::vector<std::vector<int>> km { { SubTune, SubLevel, SubDrive, SubPan, SubFxSend }, { SubAttack, SubDecay, SubSustain, SubRelease, SubLfoRate, SubLfoDepth } };
    for (int pg = 0; pg < 2; ++pg)
    {
        combos.emplace_back(); knobs.emplace_back();
        for (int p : cm[(size_t) pg]) { auto* x = own (makeControl (ctx, sub (p), accent)); combos.back().push_back (x); addToPage (pg, x); }
        for (int p : km[(size_t) pg]) { auto* x = own (makeControl (ctx, sub (p), accent)); knobs.back().push_back (x); addToPage (pg, x); }
    }
}
void SubPanel::resized()
{
    layoutPower(); layoutTabs();
    for (size_t pg = 0; pg < combos.size(); ++pg)
    {
        auto b = body().reduced (4, 4);
        flowLayout (b.removeFromTop (2 * 44), combos[pg], 136, 44);
        b.removeFromTop (8);
        flowLayout (b, knobs[pg], 90, 84);
    }
}

NoisePanel::NoisePanel (EditorContext& c) : PanelBase (c, "NOISE", ui::col::noise)
{
    using namespace pid;
    addPower (noise (NzOn));
    setupPages ({ "MAIN", "SHAPE", "CHARACTER" }, 80);
    const std::vector<std::vector<int>> cm { { NzType, NzFilterType, NzOutput }, { NzLfoShape, NzLfoDest }, {} };
    const std::vector<std::vector<int>> km { { NzFrequency, NzResonance, NzLevel, NzWidth, NzPan, NzFxSend },
                                             { NzAttack, NzDecay, NzSustain, NzRelease, NzModAmount, NzModRate, NzLfoRate, NzLfoDepth, NzHpfCutoff, NzHpfRes },
                                             { NzAir, NzFriction, NzFeather, NzWind, NzOrganic } };
    for (int pg = 0; pg < 3; ++pg)
    {
        combos.emplace_back(); knobs.emplace_back();
        for (int p : cm[(size_t) pg]) { auto* x = own (makeControl (ctx, noise (p), accent)); combos.back().push_back (x); addToPage (pg, x); }
        for (int p : km[(size_t) pg]) { auto* x = own (makeControl (ctx, noise (p), accent)); knobs.back().push_back (x); addToPage (pg, x); }
    }
}
void NoisePanel::resized()
{
    layoutPower(); layoutTabs();
    for (size_t pg = 0; pg < combos.size(); ++pg)
    {
        auto b = body().reduced (4, 4);
        if (! combos[pg].empty()) { flowLayout (b.removeFromTop (44), combos[pg], 100, 44); b.removeFromTop (8); }
        const int n = (int) knobs[pg].size();
        flowLayout (b, knobs[pg], n > 6 ? 62 : 96, n > 6 ? 76 : (n > 5 ? 100 : 110));
    }
}

//==============================================================================
FxCell::FxCell (EditorContext& c, int f, std::function<void (int, int)> mv) : fx (f), ctx (c), moveFn (std::move (mv))
{
    const juce::Colour accents[4] { ui::col::fx, ui::col::noise, ui::col::sourceAccent (4), ui::col::sourceAccent (3) };
    const auto accent = accents[f % 4];
    power = std::make_unique<ParamToggle> (ctx, pid::fx (f, pid::FxOn), "", ParamToggle::Style::Led);
    addAndMakeVisible (*power);
    for (auto* b : { &left, &right, &presetBtn }) { addAndMakeVisible (*b); b->setTooltip (b == &presetBtn ? "Effect presets" : "Move in chain"); }
    left.onClick = [this] { moveFn (fx, -1); };
    right.onClick = [this] { moveFn (fx, +1); };
    presetBtn.onClick = [this]
    {
        juce::PopupMenu m;
        m.addItem (1, "Save effect preset...");
        const auto names = ctx.proc.presetManager().effectPresets (fx);
        if (! names.isEmpty()) m.addSeparator();
        for (int i = 0; i < names.size(); ++i) m.addItem (100 + i, names[i]);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBtn), [this, names] (int r)
        {
            if (r == 1)
            {
                auto* w = new juce::AlertWindow ("Save effect preset", kEffectInfo[fx].title, juce::MessageBoxIconType::NoIcon);
                w->addTextEditor ("name", "My " + juce::String (kEffectInfo[fx].title).toLowerCase());
                w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0);
                w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int res)
                {
                    if (res == 1) ctx.proc.presetManager().saveEffectPreset (fx, w->getTextEditorContents ("name"));
                }), true);
            }
            else if (r >= 100) ctx.proc.presetManager().loadEffectPreset (fx, names[r - 100]);
        });
    };
    controls.push_back (std::make_unique<ParamKnob> (ctx, pid::fx (f, pid::FxMix), "Mix", accent)); wide.push_back (false);
    controls.push_back (std::make_unique<ParamKnob> (ctx, pid::fx (f, pid::FxLevel), "Level", accent)); wide.push_back (false);
    for (int k = 0; k < kEffectInfo[f].numParams; ++k)
    {
        const int idx = pid::fxParam (f, k);
        juce::String label (ParamRegistry::get().def (idx).name);
        label = label.fromFirstOccurrenceOf (juce::String (kEffectInfo[f].title) + " ", false, false);
        static const std::pair<const char*, const char*> fxShort[] {
        { "Harmony Interval", "Interval" },
        { "Harmonizer", "Harmony" },
        { "Shift Amount", "Shift" },
        { "Mod Depth", "Depth" },
        { "Mod Rate", "Rate" },
        { "Harmonic Stretch", "Stretch" },
        { "Spectral Movement", "Movement" },
        { "Spectral Saturation", "Saturate" },
        { "Harmonic Destruction", "Destroy" },
        { "Spectral Fold", "Fold" },
        { "Grain Size", "Size" },
        { "Time Stretch", "Stretch" },
        { "Temporal Scatter", "Scatter" },
        { "Random Playback", "Random" },
        { "Fragmentation", "Fragment" },
        { "Probability", "Prob" },
        { "Octave Blend", "Octave" },
        { "Low Enhance", "Enhance" },
        { "Stereo Position", "Position" },
        { "Movement Rate", "Rate" },
        { "Follow Motion", "Follow" },
        { "Room Size", "Size" },
        { "Pre-Delay", "Pre-Delay" },
        { "Frequency Shift", "Shift" },
        { "Air Absorption", "Air" },
        { "Stereo Offset", "Offset" },
        { "Stereo Spread", "Spread" },
        { "Pitch Shift", "Shift" },
        { "Micro Pitch", "Micro" },
        { "Pitch Mod Rate", "Mod Rate" },
        { "Pitch Mod Depth", "Mod Depth" },
        { "Spectral Freeze", "Freeze" },
        { "Randomization", "Random" },
        { "Spectral Saturation", "Saturate" } };
        for (auto& [from, to] : fxShort) if (label == from) { label = to; break; }
        controls.push_back (makeControl (ctx, idx, accent, label));
        wide.push_back (ParamRegistry::get().def (idx).kind == ParamKind::Choice);
    }
    for (auto& cc : controls) addAndMakeVisible (*cc);
    int units = 0, pg = 0;
    for (size_t i = 0; i < controls.size(); ++i)
    {
        const int u = wide[i] ? 2 : 1;
        if (units + u > 5) { ++pg; units = 0; }
        pageOf.push_back (pg); units += u;
    }
    numPages = pg + 1;
    pageBtn.setButtonText ("1/" + juce::String (numPages));
    pageBtn.setTooltip ("More parameters");
    pageBtn.onClick = [this] { page = (page + 1) % numPages; updatePage(); };
    addAndMakeVisible (pageBtn);
    pageBtn.setVisible (numPages > 1);
    updatePage();
}

void FxCell::updatePage()
{
    for (size_t i = 0; i < controls.size(); ++i) controls[i]->setVisible (pageOf[i] == page);
    pageBtn.setButtonText (juce::String (page + 1) + "/" + juce::String (numPages));
    resized();
}

void FxCell::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (ui::col::section); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (ui::col::panelEdge); g.drawRoundedRectangle (r, 4.0f, 1.0f);
    auto h = r.withHeight (24.0f);
    g.setColour (ui::col::header); g.fillRoundedRectangle (h, 4.0f);
    g.setColour (ui::col::headerText); g.setFont (ui::titleFont (12.0f).withExtraKerningFactor (0.06f));
    g.drawFittedText (kEffectInfo[fx].title, 28, 0, getWidth() - 130, 24, juce::Justification::centredLeft, 1, 0.7f);
}

void FxCell::resized()
{
    power->setBounds (4, 2, 20, 20);
    presetBtn.setBounds (getWidth() - 22, 3, 18, 18);
    right.setBounds (getWidth() - 42, 3, 18, 18);
    left.setBounds (getWidth() - 62, 3, 18, 18);
    pageBtn.setBounds (getWidth() - 96, 3, 30, 18);
    std::vector<juce::Component*> items; std::vector<bool> w;
    for (size_t i = 0; i < controls.size(); ++i) if (pageOf.empty() || pageOf[i] == page) { items.push_back (controls[i].get()); w.push_back (wide[i]); }
    auto area = getLocalBounds().withTrimmedTop (28).reduced (4, 2);
    flowLayout (area.withSizeKeepingCentre (area.getWidth(), 72), items, area.getWidth() / 5, 72, 2 * (area.getWidth() / 5), w);
}

FxSection::FxSection (EditorContext& c) : PanelBase (c, "CINEMATIC MASTER EFFECTS", ui::col::fx)
{
    for (int e = 0; e < kNumEffects; ++e)
    {
        cells.push_back (std::make_unique<FxCell> (ctx, e, [this] (int fx, int dir) { move (fx, dir); }));
        addAndMakeVisible (*cells.back());
    }
    routing = std::make_unique<ParamChoice> (ctx, pid::global (pid::FxRouting), "");
    addAndMakeVisible (*routing);
    addAndMakeVisible (chain);
    startTimerHz (4);
}

void FxSection::move (int fxIndex, int dir)
{
    auto order = ctx.proc.getEffectOrder();
    int pos = 0; for (int i = 0; i < kNumEffects; ++i) if (order[(size_t) i] == fxIndex) pos = i;
    const int other = pos + dir;
    if (other < 0 || other >= kNumEffects) return;
    std::swap (order[(size_t) pos], order[(size_t) other]);
    ctx.proc.setEffectOrder (order);
    resized();
}

void FxSection::resized()
{
    routing->setBounds (getWidth() - 150, 3, 140, 24);
    chain.setBounds (300, 4, getWidth() - 470, 22);
    auto b = getLocalBounds().reduced (8, 0).withTrimmedTop (kHeader + 8).withTrimmedBottom (8);
    const int cols = 6, gap = 8;
    const int cw = (b.getWidth() - (cols - 1) * gap) / cols, ch = (b.getHeight() - gap) / 2;
    const auto order = ctx.proc.getEffectOrder();
    for (int slot = 0; slot < kNumEffects; ++slot)
    {
        const int e = order[(size_t) slot];
        const int row = slot / cols, col = slot % cols;
        cells[(size_t) e]->setBounds (b.getX() + col * (cw + gap), b.getY() + row * (ch + gap), cw, ch);
    }
    timerCallback();
}

void FxSection::timerCallback()
{
    const auto order = ctx.proc.getEffectOrder();
    juce::StringArray names;
    for (int e : order) names.add (juce::String (kEffectInfo[e].key).toUpperCase());
    const auto txt = names.joinIntoString (" > ");
    if (txt != chain.getProperties()["t"].toString())
    {
        chain.getProperties().set ("t", txt);
        chain.setText (txt, "SIGNAL CHAIN");
        resized();
    }
}

//==============================================================================
SpectrumDisplay::SpectrumDisplay (EditorContext& c) : ctx (c)
{
    fifo.assign (2048, 0.0f); fftData.assign (4096, 0.0f); spectrum.assign (160, -100.0f);
    startTimerHz (30);
}

void SpectrumDisplay::timerCallback()
{
    float buf[2048];
    int got;
    while ((got = ctx.proc.readScope (buf, 2048)) > 0)
        for (int i = 0; i < got; ++i)
        {
            fifo[(size_t) fifoPos++] = buf[i];
            if (fifoPos >= 2048)
            {
                fifoPos = 0;
                std::copy (fifo.begin(), fifo.end(), fftData.begin());
                std::fill (fftData.begin() + 2048, fftData.end(), 0.0f);
                window.multiplyWithWindowingTable (fftData.data(), 2048);
                fft.performFrequencyOnlyForwardTransform (fftData.data());
                const double sr = std::max (8000.0, ctx.proc.getSampleRate());
                for (int b = 0; b < (int) spectrum.size(); ++b)
                {
                    const double f0 = 20.0 * std::pow (1000.0, (double) b / spectrum.size()), f1 = 20.0 * std::pow (1000.0, (double) (b + 1) / spectrum.size());
                    int k0 = (int) (f0 / sr * 2048.0), k1 = std::max (k0 + 1, (int) (f1 / sr * 2048.0));
                    float m = 0.0f; for (int k = k0; k < std::min (k1, 1024); ++k) m = std::max (m, fftData[(size_t) k]);
                    const float db = juce::Decibels::gainToDecibels (m / 512.0f, -100.0f);
                    auto& s = spectrum[(size_t) b];
                    s = db > s ? s + (db - s) * 0.6f : s + (db - s) * 0.12f;
                }
            }
        }
    const float pl = ctx.proc.engine().peakL.load(), pr = ctx.proc.engine().peakR.load();
    meterL = std::max (pl, meterL * 0.85f); meterR = std::max (pr, meterR * 0.85f);
    peakHold = std::max (peakHold * 0.995f, std::max (pl, pr));
    repaint();
}

void SpectrumDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    ui::drawDisplayBackground (g, r, 6.0f);
    auto in = r.reduced (12.0f, 10.0f);
    auto meterArea = in.removeFromRight (70.0f);
    auto top = in.removeFromTop (34.0f);
    // info line: light lettering
    const bool fresh = juce::Time::getMillisecondCounter() - infoTime < 4000;
    g.setColour (ui::col::lcdDim); g.setFont (ui::lcdFont (11.0f));
    g.drawText (fresh ? infoName : ctx.proc.presetManager().currentCategory().toUpperCase(), top.removeFromTop (14.0f), juce::Justification::centredLeft);
    g.setColour (ui::col::lcdText); g.setFont (ui::lcdFont (17.0f));
    g.drawText (fresh ? infoValue : ctx.proc.presetManager().currentPresetName(), top, juce::Justification::centredLeft);

    auto plot = in.withTrimmedBottom (16.0f).withTrimmedLeft (26.0f);
    const float dbTop = 0.0f, dbBot = -90.0f;
    auto yFor = [&] (float db) { return juce::jmap (juce::jlimit (dbBot, dbTop, db), dbTop, dbBot, plot.getY(), plot.getBottom()); };
    auto xFor = [&] (double hz) { return plot.getX() + (float) (std::log (hz / 20.0) / std::log (1000.0)) * plot.getWidth(); };
    g.setFont (ui::lcdFont (10.0f));
    for (float db : { 0.0f, -18.0f, -36.0f, -54.0f, -72.0f })
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawHorizontalLine ((int) yFor (db), plot.getX(), plot.getRight());
        g.setColour (ui::col::lcdDim); g.drawText (juce::String ((int) db), (int) in.getX(), (int) yFor (db) - 6, 24, 12, juce::Justification::centredLeft);
    }
    static const double gridHz[6] { 50.0, 100.0, 500.0, 1000.0, 5000.0, 10000.0 };
    static const char* const gridTxt[6] { "50", "100", "500", "1K", "5K", "10K" };
    for (int gi = 0; gi < 6; ++gi)
    {
        const double hz = gridHz[gi]; const char* txt = gridTxt[gi];
        const float x = xFor (hz);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (ui::col::lcdDim); g.drawText (txt, (int) x - 15, (int) plot.getBottom() + 2, 30, 12, juce::Justification::centred);
    }
    juce::Path p; p.startNewSubPath (plot.getX(), plot.getBottom());
    for (int b = 0; b < (int) spectrum.size(); ++b)
        p.lineTo (plot.getX() + plot.getWidth() * ((float) b + 0.5f) / (float) spectrum.size(), yFor (spectrum[(size_t) b] + 4.5f * std::log2 ((float) b / 16.0f + 1.0f)));   // +4.5 dB/oct tilt: pink-flat display
    p.lineTo (plot.getRight(), plot.getBottom()); p.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffB5B1AA).withAlpha (0.75f), 0, plot.getY(), juce::Colour (0xff4A4743).withAlpha (0.6f), 0, plot.getBottom(), false));
    g.fillPath (p);
    g.setColour (juce::Colour (0xffF4F1EA)); g.strokePath (p, juce::PathStrokeType (1.3f));

    // output meters (right), scale like a vintage gain-reduction display
    auto m = meterArea.reduced (6.0f, 0.0f).withTrimmedBottom (22.0f);
    auto bar = [&] (juce::Rectangle<float> br, float v)
    {
        g.setColour (juce::Colour (0xff1E1C1A)); g.fillRoundedRectangle (br, 2.0f);
        const float db = juce::Decibels::gainToDecibels (v, -60.0f);
        const float h = juce::jmap (db, -60.0f, 0.0f, 0.0f, br.getHeight());
        auto f = br.withTop (br.getBottom() - h);
        g.setGradientFill (juce::ColourGradient (ui::col::lcdText, 0, br.getY(), juce::Colour (0xff6F6B64), 0, br.getBottom(), false));
        g.fillRoundedRectangle (f, 2.0f);
        if (db > -1.0f) { g.setColour (ui::col::ledOn); g.fillRect (br.withHeight (4.0f)); }
    };
    auto scale = m.removeFromLeft (24.0f);
    bar (m.removeFromLeft (m.getWidth() * 0.5f - 2.0f), meterL); m.removeFromLeft (4.0f); bar (m, meterR);
    g.setColour (ui::col::lcdDim); g.setFont (ui::lcdFont (9.5f));
    for (float db : { 0.0f, -6.0f, -12.0f, -24.0f, -48.0f })
    {
        const float y = juce::jmap (db, -60.0f, 0.0f, scale.getBottom(), scale.getY());
        g.drawText (juce::String ((int) db), (int) scale.getX(), (int) y - 5, 22, 10, juce::Justification::centredRight);
    }
    g.setColour (ui::col::lcdText); g.setFont (ui::lcdFont (15.0f));
    g.drawText (juce::String (juce::Decibels::gainToDecibels (peakHold, -60.0f), 1), meterArea.removeFromBottom (20.0f), juce::Justification::centred);
}

//==============================================================================
HeaderBar::HeaderBar (EditorContext& c, std::function<void (float)> z) : ctx (c), zoomFn (std::move (z))
{
    for (auto* b : { &prev, &next, &presetName, &menu, &fav, &randomBtn, &morphA, &morphB }) addAndMakeVisible (*b);
    presetName.getProperties().set ("style", "lcd");
    prev.onClick = [this] { ctx.proc.presetManager().previous(); refreshPresetName(); };
    next.onClick = [this] { ctx.proc.presetManager().next(); refreshPresetName(); };
    presetName.onClick = [this] { showPresetMenu(); };
    menu.onClick = [this] { showPresetMenu(); };
    fav.setClickingTogglesState (false);
    fav.onClick = [this]
    {
        auto& pm = ctx.proc.presetManager();
        const int i = pm.currentPresetIndex();
        if (juce::isPositiveAndBelow (i, pm.all().size())) { const auto& p = pm.all().getReference (i); pm.setFavourite (p, ! pm.isFavourite (p)); }
        refreshPresetName();
    };
    addAndMakeVisible (search);
    search.setTextToShowWhenEmpty ("search presets", ui::col::lcdDim);
    search.setFont (ui::lcdFont (13.0f));
    search.onReturnKey = [this] { showPresetMenu(); };
    randomBtn.onClick = [this] { showRandomMenu(); };
    morphA.onClick = [this] { ctx.proc.setMorphSlot (0); morphA.setToggleState (true, juce::dontSendNotification); };
    morphB.onClick = [this] { ctx.proc.setMorphSlot (1); morphB.setToggleState (true, juce::dontSendNotification); };
    morphA.setTooltip ("Capture current sound as morph source A");
    morphB.setTooltip ("Capture current sound as morph target B");

    randomAmt = std::make_unique<ParamKnob> (ctx, pid::global (pid::RandomIntensity), "Intensity", ui::col::global);
    morph     = std::make_unique<ParamKnob> (ctx, pid::global (pid::PresetMorph), "Morph", ui::col::global);
    natural   = std::make_unique<ParamKnob> (ctx, pid::global (pid::NaturalLevel), "Natural", ui::col::sourceAccent (3));
    cinematic = std::make_unique<ParamKnob> (ctx, pid::global (pid::CinematicLevel), "Cinematic", ui::col::fx);
    master    = std::make_unique<ParamKnob> (ctx, pid::global (pid::MasterVolume), "Master", ui::col::noise);
    for (auto* k : { randomAmt.get(), morph.get(), natural.get(), cinematic.get(), master.get() }) addAndMakeVisible (*k);
    addAndMakeVisible (info);

    addAndMakeVisible (zoom);
    zoom.addItemList ({ "50%", "75%", "100%", "125%", "150%" }, 1);
    zoom.onChange = [this] { static const float z[5] { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f }; if (zoomFn) zoomFn (z[juce::jlimit (0, 4, zoom.getSelectedItemIndex())]); };
    refreshPresetName();
    startTimerHz (4);
}

void HeaderBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setGradientFill (juce::ColourGradient (ui::col::header, 0, 0, ui::col::creamLow, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (ui::col::panelEdge); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    // logotype
    g.setColour (ui::col::ink);
    g.setFont (ui::titleFont (42.0f).withExtraKerningFactor (0.28f));
    g.drawText ("NATURA", 22, 8, 320, 50, juce::Justification::centredLeft);
    g.setColour (ui::col::inkSoft);
    g.setFont (ui::bodyFont (9.8f, true).withExtraKerningFactor (0.12f));
    g.drawText ("PROCEDURAL NATURE SYNTHESIS & CINEMATIC SOUND DESIGN", 24, 58, 420, 16, juce::Justification::centredLeft);
    for (int s = 0; s < 8; ++s) { g.setColour (ui::col::sourceAccent (s)); g.fillRoundedRectangle (24.0f + (float) s * 14.0f, 78.0f, 11.0f, 3.5f, 1.5f); }
    // separators
    g.setColour (ui::col::panelEdge);
    for (int x : { 454, 1000, 1176, 1460 }) g.drawVerticalLine (x, 12.0f, (float) getHeight() - 12.0f);
    ui::drawTag (g, { 470.0f, 6.0f, 64.0f, 13.0f }, "PRESET", ui::col::ink);
    ui::drawTag (g, { 1016.0f, 6.0f, 70.0f, 13.0f }, "RANDOM", ui::col::ink);
    ui::drawTag (g, { 1192.0f, 6.0f, 60.0f, 13.0f }, "MORPH", ui::col::ink);
    ui::drawTag (g, { 1470.0f, 6.0f, 64.0f, 13.0f }, "OUTPUT", ui::col::ink);
    ui::drawTag (g, { (float) getWidth() - 86.0f, 6.0f, 52.0f, 13.0f }, "ZOOM", ui::col::ink);
}

void HeaderBar::resized()
{
    const int y = 26, h = 28;
    prev.setBounds (470, y, 26, h);
    presetName.setBounds (500, y, 300, h);
    next.setBounds (804, y, 26, h);
    fav.setBounds (834, y, 28, h);
    menu.setBounds (866, y, 120, h);
    search.setBounds (500, y + h + 6, 300, 22);
    randomBtn.setBounds (1016, y, 100, h);
    randomAmt->setBounds (1120, 14, 50, 66);
    morphA.setBounds (1192, y, 30, h); morphB.setBounds (1226, y, 30, h);
    morph->setBounds (1262, 14, 50, 66);
    info.setBounds (1318, 20, 134, 50);
    natural->setBounds (1468, 18, 56, 66); cinematic->setBounds (1524, 18, 56, 66); master->setBounds (1580, 18, 56, 66);
    zoom.setBounds (getWidth() - 86, y, 76, h);
}

void HeaderBar::refreshPresetName()
{
    auto& pm = ctx.proc.presetManager();
    presetName.setButtonText (pm.currentCategory().toUpperCase() + "  /  " + pm.currentPresetName());
    const int i = pm.currentPresetIndex();
    const bool isFav = juce::isPositiveAndBelow (i, pm.all().size()) && pm.isFavourite (pm.all().getReference (i));
    fav.setToggleState (isFav, juce::dontSendNotification);
    fav.setButtonText (isFav ? "*" : "+");
    fav.setTooltip (isFav ? "Remove from favourites" : "Add to favourites");
}

void HeaderBar::timerCallback() { refreshPresetName(); }

void HeaderBar::showPresetMenu()
{
    auto& pm = ctx.proc.presetManager();
    pm.refresh();
    juce::PopupMenu m;
    const auto& all = pm.all();
    const auto query = search.getText().trim();
    if (query.isNotEmpty())
    {
        juce::PopupMenu res;
        for (int i = 0; i < all.size(); ++i) if (all[i].name.containsIgnoreCase (query) || all[i].category.containsIgnoreCase (query)) res.addItem (1000 + i, all[i].category + " / " + all[i].name);
        m.addSubMenu ("Search: \"" + query + "\"", res);
        m.addSeparator();
    }
    juce::PopupMenu favs;
    for (int i = 0; i < all.size(); ++i) if (pm.isFavourite (all[i])) favs.addItem (1000 + i, all[i].category + " / " + all[i].name);
    m.addSubMenu ("Favourites", favs, favs.getNumItems() > 0);
    m.addSeparator();
    for (const auto& cat : PresetManager::categories())
    {
        juce::PopupMenu sub;
        for (int i = 0; i < all.size(); ++i)
            if (all[i].category == cat) sub.addItem (1000 + i, (all[i].factory ? "" : "[U] ") + all[i].name + (pm.isFavourite (all[i]) ? "  *" : ""), true, i == pm.currentPresetIndex());
        m.addSubMenu (cat, sub, sub.getNumItems() > 0);
    }
    m.addSeparator();
    m.addItem (1, "Save"); m.addItem (2, "Save As..."); m.addItem (3, "Rename...", pm.currentIsUser()); m.addItem (4, "Delete", pm.currentIsUser());
    m.addSeparator();
    m.addItem (5, "Import..."); m.addItem (6, "Export..."); m.addItem (7, "Init Patch");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetName), [this] (int r)
    {
        auto& p = ctx.proc.presetManager();
        auto report = [] (const juce::Result& res) { if (res.failed()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "NATURA", res.getErrorMessage()); };
        if (r >= 1000) { p.loadIndex (r - 1000); }
        else if (r == 1) report (p.save());
        else if (r == 2 || r == 3)
        {
            auto* w = new juce::AlertWindow (r == 2 ? "Save preset as" : "Rename preset", "", juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", p.currentPresetName());
            if (r == 2) { w->addComboBox ("cat", PresetManager::categories(), "Category"); if (auto* cb = w->getComboBoxComponent ("cat")) cb->setText (p.currentCategory(), juce::dontSendNotification); }
            w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, r, report] (int res)
            {
                if (res != 1) return;
                auto& pmgr = ctx.proc.presetManager();
                const auto name = w->getTextEditorContents ("name");
                if (r == 2) { auto* cb = w->getComboBoxComponent ("cat"); report (pmgr.saveAs (name, cb ? cb->getText() : pmgr.currentCategory())); }
                else { const int i = pmgr.currentPresetIndex(); if (juce::isPositiveAndBelow (i, pmgr.all().size())) report (pmgr.rename (pmgr.all().getReference (i), name)); }
                refreshPresetName();
            }), true);
        }
        else if (r == 4)
        {
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete preset", "Delete \"" + p.currentPresetName() + "\"?", "Delete", "Cancel", nullptr,
                juce::ModalCallbackFunction::create ([this, report] (int res)
                {
                    auto& pmgr = ctx.proc.presetManager();
                    const int i = pmgr.currentPresetIndex();
                    if (res == 1 && juce::isPositiveAndBelow (i, pmgr.all().size())) report (pmgr.remove (pmgr.all().getReference (i)));
                }));
        }
        else if (r == 5 || r == 6)
        {
            chooser = std::make_unique<juce::FileChooser> (r == 5 ? "Import NATURA preset" : "Export NATURA preset", PresetManager::userDirectory(), "*.natpreset");
            const int flags = r == 5 ? (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles)
                                     : (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting);
            chooser->launchAsync (flags, [this, r, report] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                report (r == 5 ? ctx.proc.presetManager().importFile (f) : ctx.proc.presetManager().exportCurrent (f));
            });
        }
        else if (r == 7) p.initialise();
        refreshPresetName();
    });
}

void HeaderBar::showRandomMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "Randomize selected source (" + juce::String (kSourceInfo[ctx.selectedSource].title) + ")");
    m.addItem (2, "Randomize all sources");
    m.addItem (3, "Randomize physical parameters");
    m.addItem (4, "Randomize effects");
    m.addItem (5, "Randomize everything");
    m.addSeparator();
    m.addItem (6, "Generate new combination");
    m.addSeparator();
    m.addItem (7, "Unlock all parameters", ! ctx.proc.lockedParams().empty());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&randomBtn), [this] (int r)
    {
        if (r <= 0) return;
        if (r == 7) { auto copy = ctx.proc.lockedParams(); for (int i : copy) ctx.proc.setLocked (i, false); return; }
        using S = PresetManager::RandomScope;
        const S scopes[6] { S::SelectedSource, S::AllSources, S::PhysicalOnly, S::Effects, S::Everything, S::GenerateNew };
        const float amt = ctx.proc.param (pid::global (pid::RandomIntensity))->convertFrom0to1 (ctx.proc.param (pid::global (pid::RandomIntensity))->getValue());
        ctx.proc.presetManager().randomise (scopes[r - 1], ctx.selectedSource, amt, ctx.proc.lockedParams());
        refreshPresetName();
    });
}
