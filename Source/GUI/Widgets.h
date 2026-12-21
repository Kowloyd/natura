// NATURA — parameter-bound controls. Every control is attached to a real host parameter.
#pragma once
#include "NaturaLookAndFeel.h"
#include "../Plugin/PluginProcessor.h"

/** Shared editor services handed to every control / panel. */
struct EditorContext
{
    NaturaProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    std::function<void (const juce::String& name, const juce::String& value)> showInfo;
    std::function<void (int)> selectSource;
    int selectedSource = 0;
    juce::String idOf (int index) const { return juce::String (natura::ParamRegistry::get().def (index).id); }
};

/** Right-click menu shared by all controls: MIDI learn, randomiser lock, reset to default. */
void showParamMenu (EditorContext& ctx, int paramIndex, juce::Component* target);

//==============================================================================
class ParamKnob final : public juce::Component
{
public:
    ParamKnob (EditorContext& c, int paramIndex, const juce::String& label, juce::Colour accent);
    void rebind (int paramIndex, juce::Colour accent);
    void setLabel (const juce::String& t) { label = t; repaint(); }
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int parameterIndex() const noexcept { return index; }
    juce::Slider slider;
private:
    void announce();
    EditorContext& ctx;
    int index;
    juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class ParamToggle final : public juce::Component
{
public:
    enum class Style { Led, Bat, Push };
    ParamToggle (EditorContext& c, int paramIndex, const juce::String& text, Style style);
    void rebind (int paramIndex);
    void resized() override { button.setBounds (getLocalBounds()); }
    void mouseDown (const juce::MouseEvent&) override;
    juce::ToggleButton button;
private:
    EditorContext& ctx;
    int index;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
class ParamChoice final : public juce::Component
{
public:
    ParamChoice (EditorContext& c, int paramIndex, const juce::String& label);
    void rebind (int paramIndex);
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::ComboBox box;
private:
    void fill();
    EditorContext& ctx;
    int index;
    juce::String label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

//==============================================================================
/** Small black LCD readout with light lettering. */
class LcdLabel final : public juce::Component
{
public:
    void setText (const juce::String& t, const juce::String& sub = {}) { if (t != text || sub != subText) { text = t; subText = sub; repaint(); } }
    void setJustification (juce::Justification j) { just = j; }
    void paint (juce::Graphics& g) override
    {
        ui::drawDisplayBackground (g, getLocalBounds().toFloat(), 4.0f);
        auto r = getLocalBounds().reduced (7, 2);
        if (subText.isNotEmpty())
        {
            g.setColour (ui::col::lcdDim); g.setFont (ui::lcdFont (juce::jmin (10.5f, getHeight() * 0.32f)));
            g.drawText (subText, r.removeFromTop (getHeight() / 2 - 2), just, true);
        }
        g.setColour (ui::col::lcdText); g.setFont (ui::lcdFont (juce::jmin (14.0f, (float) r.getHeight() * 0.72f)));
        g.drawFittedText (text, r, just, 1, 0.6f);
    }
private:
    juce::String text, subText;
    juce::Justification just { juce::Justification::centredLeft };
};

/** Utility: lays a list of components out in a centred flow grid. */
void flowLayout (juce::Rectangle<int> area, const std::vector<juce::Component*>& items, int cellW, int cellH, int wideCellW = 0,
                 const std::vector<bool>& wide = {});
