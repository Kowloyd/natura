#include "Widgets.h"

void showParamMenu (EditorContext& ctx, int index, juce::Component* target)
{
    auto* p = ctx.proc.param (index);
    if (p == nullptr) return;
    juce::PopupMenu m;
    m.addSectionHeader (p->getName (64));
    const int cc = ctx.proc.ccForParam (index);
    m.addItem (1, ctx.proc.isLearning() ? "MIDI Learn (waiting...)" : "MIDI Learn");
    m.addItem (2, cc >= 0 ? "Clear MIDI CC " + juce::String (cc) : "Clear MIDI CC", cc >= 0);
    m.addSeparator();
    m.addItem (3, "Lock from Randomizer", true, ctx.proc.isLocked (index));
    m.addItem (4, "Reset to Default");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [&ctx, index] (int r)
    {
        auto* prm = ctx.proc.param (index);
        if (prm == nullptr) return;
        if (r == 1) { ctx.proc.startMidiLearn (index); if (ctx.showInfo) ctx.showInfo ("MIDI LEARN", "move a controller for " + prm->getName (40)); }
        else if (r == 2) ctx.proc.clearMidiLearn (index);
        else if (r == 3) ctx.proc.setLocked (index, ! ctx.proc.isLocked (index));
        else if (r == 4) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture(); }
    });
}

//==============================================================================
ParamKnob::ParamKnob (EditorContext& c, int paramIndex, const juce::String& l, juce::Colour accent)
    : ctx (c), index (paramIndex), label (l)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setVelocityBasedMode (false);
    slider.setMouseDragSensitivity (220);
    slider.setPopupMenuEnabled (false);
    slider.addMouseListener (this, false);
    slider.onValueChange = [this] { announce(); };
    addAndMakeVisible (slider);
    rebind (paramIndex, accent);
}

void ParamKnob::rebind (int paramIndex, juce::Colour accent)
{
    index = paramIndex;
    attachment.reset();
    slider.getProperties().set ("accent", (juce::int64) accent.getARGB());
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (ctx.apvts, ctx.idOf (index), slider);
    if (auto* p = ctx.proc.param (index)) slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    repaint();
}

void ParamKnob::resized()
{
    auto r = getLocalBounds();
    const int labelH = juce::jlimit (10, 14, getHeight() / 5);
    r.removeFromBottom (labelH);
    const int s = juce::jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void ParamKnob::paint (juce::Graphics& g)
{
    const int labelH = juce::jlimit (10, 14, getHeight() / 5);
    auto lr = getLocalBounds().removeFromBottom (labelH);
    g.setColour (ui::col::ink);
    g.setFont (ui::bodyFont ((float) labelH * 0.78f, true));
    g.drawFittedText (label.toUpperCase(), lr, juce::Justification::centred, 1, 0.55f);
    if (ctx.proc.isLocked (index)) { g.setColour (ui::col::ledOn); g.fillEllipse ((float) getWidth() - 7.0f, 2.0f, 5.0f, 5.0f); }
}

void ParamKnob::announce()
{
    if (auto* p = ctx.proc.param (index); p != nullptr && ctx.showInfo)
        ctx.showInfo (p->getName (48).toUpperCase(), p->getCurrentValueAsText());
}
void ParamKnob::mouseEnter (const juce::MouseEvent&) { announce(); }
void ParamKnob::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) showParamMenu (ctx, index, this); }

//==============================================================================
ParamToggle::ParamToggle (EditorContext& c, int paramIndex, const juce::String& text, Style style) : ctx (c), index (paramIndex)
{
    button.setButtonText (text);
    button.getProperties().set ("style", style == Style::Led ? "led" : style == Style::Bat ? "bat" : "push");
    button.addMouseListener (this, false);
    button.onStateChange = [this]
    {
        if (auto* p = ctx.proc.param (index); p != nullptr && ctx.showInfo && button.isMouseOver()) ctx.showInfo (p->getName (48).toUpperCase(), p->getCurrentValueAsText());
    };
    addAndMakeVisible (button);
    rebind (paramIndex);
}
void ParamToggle::rebind (int paramIndex)
{
    index = paramIndex; attachment.reset();
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (ctx.apvts, ctx.idOf (index), button);
}
void ParamToggle::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) showParamMenu (ctx, index, this); }

//==============================================================================
ParamChoice::ParamChoice (EditorContext& c, int paramIndex, const juce::String& l) : ctx (c), index (paramIndex), label (l)
{
    box.addMouseListener (this, false);
    box.onChange = [this] { if (auto* p = ctx.proc.param (index); p != nullptr && ctx.showInfo) ctx.showInfo (p->getName (48).toUpperCase(), p->getCurrentValueAsText()); };
    addAndMakeVisible (box);
    rebind (paramIndex);
}
void ParamChoice::fill()
{
    box.clear (juce::dontSendNotification);
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (ctx.proc.param (index))) box.addItemList (c->choices, 1);
    else if (auto* b = dynamic_cast<juce::AudioParameterBool*> (ctx.proc.param (index))) { juce::ignoreUnused (b); box.addItemList ({ "Off", "On" }, 1); }
}
void ParamChoice::rebind (int paramIndex)
{
    index = paramIndex; attachment.reset();
    fill();
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (ctx.apvts, ctx.idOf (index), box);
}
void ParamChoice::resized()
{
    auto r = getLocalBounds();
    if (label.isNotEmpty()) r.removeFromTop (13);
    box.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), 24)));
}
void ParamChoice::paint (juce::Graphics& g)
{
    if (label.isEmpty()) return;
    g.setColour (ui::col::ink); g.setFont (ui::bodyFont (10.0f, true));
    g.drawFittedText (label.toUpperCase(), getLocalBounds().removeFromTop (12), juce::Justification::centredLeft, 1, 0.6f);
}
void ParamChoice::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) showParamMenu (ctx, index, this); }

//==============================================================================
void flowLayout (juce::Rectangle<int> area, const std::vector<juce::Component*>& items, int cellW, int cellH, int wideW, const std::vector<bool>& wide)
{
    // break into rows that fit area width, then centre each row
    std::vector<std::vector<int>> rows (1);
    int x = 0;
    for (int i = 0; i < (int) items.size(); ++i)
    {
        const int w = (! wide.empty() && wide[(size_t) i]) ? wideW : cellW;
        if (x + w > area.getWidth() && ! rows.back().empty()) { rows.emplace_back(); x = 0; }
        rows.back().push_back (i); x += w;
    }
    int y = area.getY();
    for (auto& row : rows)
    {
        int rowW = 0; for (int i : row) rowW += (! wide.empty() && wide[(size_t) i]) ? wideW : cellW;
        int cx = area.getX() + (area.getWidth() - rowW) / 2;
        for (int i : row)
        {
            const int w = (! wide.empty() && wide[(size_t) i]) ? wideW : cellW;
            items[(size_t) i]->setBounds (cx, y, w, cellH);
            cx += w;
        }
        y += cellH;
    }
}
