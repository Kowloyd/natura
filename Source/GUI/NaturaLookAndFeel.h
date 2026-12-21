// NATURA — visual language: warm cream hardware panels, dark wood frame, black knobs with coloured
// rings, black displays with light lettering, illuminated switches. (Inspired by the reference photo;
// no third-party branding is reproduced.)
#pragma once
#include <JuceHeader.h>

namespace ui
{
namespace col
{
    // NATURA v2 "Cool Steel": dark, modern graphite-steel palette with ice-blue accents (names kept for compatibility: "cream" = panel surface, "ink" = text)
    const juce::Colour cream      { 0xff262A31 };
    const juce::Colour creamLow   { 0xff1E2228 };
    const juce::Colour panelEdge  { 0xff384049 };
    const juce::Colour header     { 0xff2D333B };
    const juce::Colour headerText { 0xffEDEAE3 };
    const juce::Colour ink        { 0xffD6DCE2 };
    const juce::Colour inkSoft    { 0xff87909A };
    const juce::Colour section    { 0xff22262C };
    const juce::Colour chassis    { 0xff0F1215 };
    const juce::Colour woodDark   { 0xff161719 };   // frame: dark brushed graphite
    const juce::Colour woodMid    { 0xff222326 };
    const juce::Colour woodLight  { 0xff3A3C41 };
    const juce::Colour display    { 0xff0A0A0A };
    const juce::Colour displayEdge{ 0xff2B2C30 };
    const juce::Colour lcdText    { 0xffEDE9E0 };
    const juce::Colour lcdDim     { 0xff86837C };
    const juce::Colour lcdAccent  { 0xff8FD3E8 };
    const juce::Colour ledOn      { 0xff5CC8E6 };
    const juce::Colour ledOff     { 0xff22313A };
    const juce::Colour knob       { 0xff0A0A0B };
    const juce::Colour track      { 0xff13161A };

    juce::Colour sourceAccent (int s);
    const juce::Colour sub   { 0xffC9604F };
    const juce::Colour noise { 0xffD8A23B };
    const juce::Colour fx    { 0xffE07C68 };
    const juce::Colour global{ 0xff9A7A4F };
}

juce::Font titleFont (float height);
juce::Font bodyFont (float height, bool bold = false);
juce::Font lcdFont (float height);

/** Procedural textures generated once and cached. */
const juce::Image& woodTexture();
const juce::Image& paperTexture();

void drawWood (juce::Graphics& g, juce::Rectangle<float> r, bool vertical);
void drawDisplayBackground (juce::Graphics& g, juce::Rectangle<float> r, float corner = 5.0f);
void drawScrew (juce::Graphics& g, juce::Point<float> c, float radius, float angle);
void drawTag (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour ink);

class NaturaLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    NaturaLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;
    juce::Font getLabelFont (juce::Label&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize, bool over, bool down) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
};
} // namespace ui
