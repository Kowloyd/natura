#include "NaturaLookAndFeel.h"

namespace ui
{
juce::Colour col::sourceAccent (int s)
{
    static const juce::uint32 c[8] { 0xffDB7A3C, 0xffC9604F, 0xffD6A23C, 0xff8EA45B, 0xff4F90A8, 0xff8AA7B8, 0xffA07D50, 0xffB26A90 };
    return juce::Colour (c[juce::jlimit (0, 7, s)]);
}

namespace
{
juce::String titleFace()
{
   #if JUCE_MAC
    return "Futura";
   #elif JUCE_WINDOWS
    return "Bahnschrift";
   #else
    return juce::Font::getDefaultSansSerifFontName();
   #endif
}
juce::String bodyFace()
{
   #if JUCE_MAC
    return "Avenir Next";
   #elif JUCE_WINDOWS
    return "Segoe UI";
   #else
    return juce::Font::getDefaultSansSerifFontName();
   #endif
}
juce::String lcdFace()
{
   #if JUCE_MAC
    return "Menlo";
   #elif JUCE_WINDOWS
    return "Consolas";
   #else
    return juce::Font::getDefaultMonospacedFontName();
   #endif
}
}

juce::Font titleFont (float h) { return juce::Font (juce::FontOptions (titleFace(), h, juce::Font::bold)); }
juce::Font bodyFont (float h, bool bold) { return juce::Font (juce::FontOptions (bodyFace(), h, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Font lcdFont (float h) { return juce::Font (juce::FontOptions (lcdFace(), h, juce::Font::plain)); }

//==============================================================================
const juce::Image& woodTexture()
{   // dark brushed-graphite frame texture (fine horizontal streaks)
    static const juce::Image img = []
    {
        const int W = 512, H = 256;
        juce::Image im (juce::Image::RGB, W, H, false);
        juce::Random rnd (51);
        std::vector<float> streak ((size_t) H);
        for (auto& v : streak) v = rnd.nextFloat();
        {
            juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                {
                    const float t = juce::jlimit (0.0f, 1.0f, 0.35f + 0.35f * streak[(size_t) y] + 0.12f * rnd.nextFloat()
                                                                + 0.06f * std::sin ((float) x * 0.013f + streak[(size_t) y] * 6.0f));
                    bd.setPixelColour (x, y, col::woodDark.interpolatedWith (col::woodMid, t));
                }
        }
        return im;
    }();
    return img;
}

const juce::Image& paperTexture()
{
    static const juce::Image img = []
    {
        const int S = 192;
        juce::Image im (juce::Image::ARGB, S, S, true);
        juce::Random rnd (3);
        {
        juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < S; ++y)
            for (int x = 0; x < S; ++x)
            {
                const float n = rnd.nextFloat();
                bd.setPixelColour (x, y, n > 0.5f ? juce::Colours::white.withAlpha ((n - 0.5f) * 0.10f) : juce::Colours::black.withAlpha ((0.5f - n) * 0.05f));
            }
        }
        return im;
    }();
    return img;
}

void drawWood (juce::Graphics& g, juce::Rectangle<float> r, bool vertical)
{
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (r.toNearestInt());
    const auto& w = woodTexture();
    if (vertical)
        g.setFillType (juce::FillType (w, juce::AffineTransform::rotation (juce::MathConstants<float>::halfPi).translated (r.getRight(), r.getY())));
    else
        g.setFillType (juce::FillType (w, juce::AffineTransform::translation (r.getX(), r.getY())));
    g.fillRect (r);
    // lacquer sheen
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.08f), r.getX(), r.getY(),
                                             juce::Colours::black.withAlpha (0.25f), vertical ? r.getRight() : r.getX(), vertical ? r.getY() : r.getBottom(), false));
    g.fillRect (r);
}

void drawDisplayBackground (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0, 1.5f), corner);
    g.setColour (col::displayEdge);
    g.fillRoundedRectangle (r, corner);
    auto in = r.reduced (2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1A1918), in.getX(), in.getY(), col::display, in.getX(), in.getBottom(), false));
    g.fillRoundedRectangle (in, corner - 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.fillRoundedRectangle (in.removeFromTop (in.getHeight() * 0.35f), corner - 1.0f);
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float rad, float angle)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffD8D2C6), c.x - rad, c.y - rad, juce::Colour (0xff7D766B), c.x + rad, c.y + rad, false));
    g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
    g.setColour (juce::Colour (0xff4A453E));
    g.drawEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2, 0.6f);
    juce::Line<float> slot (c.x - rad * 0.7f, c.y, c.x + rad * 0.7f, c.y);
    slot.applyTransform (juce::AffineTransform::rotation (angle, c.x, c.y));
    g.drawLine (slot, rad * 0.28f);
}

void drawTag (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour ink)
{
    g.setColour (ink.withAlpha (0.55f));
    g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 0.8f);
    g.setColour (ink);
    g.setFont (bodyFont (r.getHeight() * 0.62f, true));
    g.drawFittedText (text, r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

//==============================================================================
NaturaLookAndFeel::NaturaLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, col::display);
    setColour (juce::PopupMenu::textColourId, col::lcdText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3A3328));
    setColour (juce::PopupMenu::highlightedTextColourId, col::lcdAccent);
    setColour (juce::ComboBox::textColourId, col::lcdText);
    setColour (juce::Label::textColourId, col::ink);
    setColour (juce::TextEditor::textColourId, col::lcdText);
    setColour (juce::TextEditor::highlightColourId, col::lcdAccent.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, col::lcdAccent);
    setColour (juce::TextButton::textColourOffId, col::ink);
    setColour (juce::TextButton::textColourOnId, col::ink);
    setColour (juce::AlertWindow::backgroundColourId, col::cream);
    setColour (juce::AlertWindow::textColourId, col::ink);
    setColour (juce::ResizableWindow::backgroundColourId, col::woodDark);
    setColour (juce::ScrollBar::thumbColourId, col::woodLight);
}

void NaturaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto accent = s.getProperties().contains ("accent") ? juce::Colour ((juce::uint32) (juce::int64) s.getProperties()["accent"]) : col::sourceAccent (0);
    const float size = (float) juce::jmin (w, h);
    const auto c = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    const float R = size * 0.49f;
    const float angle = start + pos * (end - start);
    const float arcR = R * 0.86f, arcW = juce::jmax (2.0f, size * 0.075f);

    // recessed track ring
    g.setColour (col::track); g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2);
    g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 0.8f);
    juce::Path full; full.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, end, true);
    g.setColour (juce::Colour (0xff2E3035));
    g.strokePath (full, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // coloured value arc with soft glow
    juce::Path val; val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, juce::jmax (start + 0.001f, angle), true);
    g.setColour (accent.withAlpha (0.25f));
    g.strokePath (val, juce::PathStrokeType (arcW * 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (val, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // black knob body
    const float K = R * 0.66f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - K, c.y - K + size * 0.04f, K * 2, K * 2);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2B2C2F), c.x, c.y - K, col::knob, c.x, c.y + K, false));
    g.fillEllipse (c.x - K, c.y - K, K * 2, K * 2);
    g.setColour (juce::Colour (0xff45474C)); g.drawEllipse (c.x - K, c.y - K, K * 2, K * 2, juce::jmax (0.8f, size * 0.018f));
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillEllipse (c.x - K * 0.7f, c.y - K * 0.85f, K * 1.4f, K * 0.8f);

    // pointer
    juce::Path ptr;
    const float pw = juce::jmax (1.6f, size * 0.05f);
    ptr.addRoundedRectangle (-pw * 0.5f, -K * 0.92f, pw, K * 0.55f, pw * 0.5f);
    g.setColour (juce::Colour (0xffF6F2EA));
    g.fillPath (ptr, juce::AffineTransform::rotation (angle).translated (c.x, c.y));

    if (! s.isEnabled()) { g.setColour (col::cream.withAlpha (0.6f)); g.fillEllipse (c.x - R, c.y - R, R * 2, R * 2); }
}

void NaturaLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& s)
{
    const auto accent = s.getProperties().contains ("accent") ? juce::Colour ((juce::uint32) (juce::int64) s.getProperties()["accent"]) : col::fx;
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const bool vert = style == juce::Slider::LinearVertical || style == juce::Slider::LinearBarVertical;
    if (style == juce::Slider::LinearBarVertical || style == juce::Slider::LinearBar)
    {   // step bars (sequencer): black display with light bar
        drawDisplayBackground (g, r, 3.0f);
        auto in = r.reduced (3.0f);
        auto bar = vert ? in.withTop (pos) : in.withRight (pos);
        g.setColour (accent.withAlpha (0.85f));
        g.fillRoundedRectangle (bar, 1.5f);
        return;
    }
    auto track = vert ? r.withSizeKeepingCentre (5.0f, r.getHeight() - 8.0f) : r.withSizeKeepingCentre (r.getWidth() - 8.0f, 5.0f);
    drawDisplayBackground (g, track, 2.5f);
    auto fill = vert ? track.withTop (pos) : track.withRight (pos);
    g.setColour (accent);
    g.fillRoundedRectangle (fill.reduced (1.0f), 1.5f);
    // cream fader cap
    auto capR = vert ? juce::Rectangle<float> (r.getCentreX() - 9.0f, pos - 5.0f, 18.0f, 10.0f) : juce::Rectangle<float> (pos - 5.0f, r.getCentreY() - 9.0f, 10.0f, 18.0f);
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (capR.translated (0, 1.5f), 2.5f);
    g.setGradientFill (juce::ColourGradient (col::cream, capR.getX(), capR.getY(), col::panelEdge, capR.getX(), capR.getBottom(), false));
    g.fillRoundedRectangle (capR, 2.5f);
    g.setColour (col::ink); g.drawRoundedRectangle (capR, 2.5f, 0.7f);
    if (vert) g.drawLine (capR.getX() + 3, capR.getCentreY(), capR.getRight() - 3, capR.getCentreY(), 1.0f);
    else g.drawLine (capR.getCentreX(), capR.getY() + 3, capR.getCentreX(), capR.getBottom() - 3, 1.0f);
}

void NaturaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hi, bool)
{
    const auto style = b.getProperties()["style"].toString();
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    if (style == "bat")
    {   // modern pill switch with label underneath
        const float tw = juce::jmin (r.getWidth() - 4.0f, 34.0f), th = tw * 0.52f;
        auto t = juce::Rectangle<float> (tw, th).withCentre ({ r.getCentreX(), r.getY() + th * 0.5f + 4.0f });
        g.setColour (on ? col::ledOn.withAlpha (0.9f) : col::track); g.fillRoundedRectangle (t, th * 0.5f);
        g.setColour (juce::Colours::white.withAlpha (hi ? 0.18f : 0.08f)); g.drawRoundedRectangle (t, th * 0.5f, 0.8f);
        const float kd = th - 4.0f;
        const float kx = on ? t.getRight() - kd - 2.0f : t.getX() + 2.0f;
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (kx, t.getY() + 3.0f, kd, kd);
        g.setColour (juce::Colour (0xffEDEAE3)); g.fillEllipse (kx, t.getY() + 2.0f, kd, kd);
        g.setColour (col::inkSoft); g.setFont (bodyFont (9.5f, true));
        g.drawText (b.getButtonText(), r.removeFromBottom (11.0f), juce::Justification::centred);
        return;
    }
    if (style == "led")
    {   // illuminated round power switch
        const float d = juce::jmin (r.getWidth(), r.getHeight());
        auto c = juce::Rectangle<float> (d, d).withCentre (r.getCentre()).reduced (1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (c.translated (0, 1.2f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffEEE9DF), c.getX(), c.getY(), juce::Colour (0xff8A8378), c.getRight(), c.getBottom(), false));
        g.fillEllipse (c);
        auto lens = c.reduced (d * 0.14f);
        if (on)
        {
            g.setColour (col::ledOn.withAlpha (0.35f)); g.fillEllipse (lens.expanded (d * 0.08f));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffD8F4FC), lens.getCentreX(), lens.getY(), col::ledOn.darker (0.2f), lens.getCentreX(), lens.getBottom(), true));
        }
        else g.setGradientFill (juce::ColourGradient (col::ledOff.brighter (0.2f), lens.getCentreX(), lens.getY(), col::ledOff.darker (0.5f), lens.getCentreX(), lens.getBottom(), false));
        g.fillEllipse (lens);
        // power glyph
        const float pr = lens.getWidth() * 0.26f;
        juce::Path p; p.addCentredArc (lens.getCentreX(), lens.getCentreY(), pr, pr, 0.0f, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
        g.setColour (juce::Colours::white.withAlpha (on ? 0.95f : 0.55f));
        g.strokePath (p, juce::PathStrokeType (juce::jmax (1.2f, d * 0.07f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (lens.getCentreX(), lens.getCentreY() - pr * 1.25f, lens.getCentreX(), lens.getCentreY() - pr * 0.2f, juce::jmax (1.2f, d * 0.07f));
        return;
    }
    // small illuminated square push button with text (sequencer steps, targets)
    auto box = r.reduced (1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (box.translated (0, 1.0f), 3.0f);
    g.setColour (on ? col::ledOn : juce::Colour (0xff2A2622));
    g.fillRoundedRectangle (box, 3.0f);
    if (on) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (box.withHeight (box.getHeight() * 0.45f), 3.0f); }
    g.setColour (hi ? col::lcdAccent : juce::Colour (0xff4A433A)); g.drawRoundedRectangle (box, 3.0f, 0.8f);
    g.setColour (on ? juce::Colours::white : col::lcdDim);
    g.setFont (bodyFont (juce::jmin (11.0f, box.getHeight() * 0.6f), true));
    g.drawFittedText (b.getButtonText(), box.toNearestInt(), juce::Justification::centred, 1, 0.6f);
}

void NaturaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    if (b.getProperties()["style"].toString() == "lcd")
    {
        drawDisplayBackground (g, r, 4.0f);
        if (hi) { g.setColour (col::lcdAccent.withAlpha (0.10f)); g.fillRoundedRectangle (r.reduced (2), 3.0f); }
        return;
    }
    const bool on = b.getToggleState();
    auto top = on ? col::lcdAccent : juce::Colour (0xff3A3C41), bottom = on ? col::lcdAccent.darker (0.25f) : juce::Colour (0xff2C2E32);
    if (hi) top = top.brighter (0.08f);
    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r.translated (0, down ? 0.5f : 0.0f), 4.0f);
    g.setColour (on ? col::lcdAccent.darker (0.4f) : juce::Colour (0xff4A4C52)); g.drawRoundedRectangle (r, 4.0f, 0.8f);
}

void NaturaLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const bool lcd = b.getProperties()["style"].toString() == "lcd";
    g.setColour (lcd ? col::lcdText : (b.getToggleState() ? juce::Colour (0xff1A1A1A) : col::ink));
    g.setFont (lcd ? lcdFont (juce::jmin (13.0f, (float) b.getHeight() * 0.5f)) : bodyFont (juce::jmin (12.0f, (float) b.getHeight() * 0.46f), true));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0).translated (0, down ? 1 : 0), juce::Justification::centred, 1, 0.7f);
}

void NaturaLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    drawDisplayBackground (g, r, 4.0f);
    juce::Path tri; const float s = juce::jmin (6.0f, (float) h * 0.22f);
    tri.addTriangle ((float) w - 9.0f - s, (float) h * 0.5f - s * 0.45f, (float) w - 9.0f, (float) h * 0.5f - s * 0.45f, (float) w - 9.0f - s * 0.5f, (float) h * 0.5f + s * 0.5f);
    g.setColour (box.isEnabled() ? col::lcdAccent : col::lcdDim); g.fillPath (tri);
}

void NaturaLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 1, box.getWidth() - 18, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setColour (juce::Label::textColourId, col::lcdText);
    label.setJustificationType (juce::Justification::centredLeft);
    label.setMinimumHorizontalScale (0.6f);
}

juce::Font NaturaLookAndFeel::getComboBoxFont (juce::ComboBox& box) { return lcdFont (juce::jmin (13.0f, (float) box.getHeight() * 0.55f)); }
juce::Font NaturaLookAndFeel::getPopupMenuFont() { return lcdFont (14.0f); }
juce::Font NaturaLookAndFeel::getLabelFont (juce::Label& l) { return bodyFont (juce::jmax (9.0f, (float) l.getHeight() * 0.8f), true); }

void NaturaLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (col::display);
    g.setColour (col::displayEdge); g.drawRect (0, 0, w, h, 1);
}

void NaturaLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                                           bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcut,
                                           const juce::Drawable* icon, const juce::Colour* textColour)
{
    if (isSeparator) { g.setColour (col::displayEdge.brighter (0.2f)); g.fillRect (area.reduced (6, area.getHeight() / 2 - 1).withHeight (1)); return; }
    LookAndFeel_V4::drawPopupMenuItem (g, area, false, isActive, isHighlighted, isTicked, hasSubMenu, text, shortcut, icon, textColour);
}

void NaturaLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int ts, int tsz, bool over, bool)
{
    g.setColour (col::woodDark.darker (0.4f)); g.fillRect (x, y, w, h);
    auto thumb = vertical ? juce::Rectangle<int> (x + 2, ts, w - 4, tsz) : juce::Rectangle<int> (ts, y + 2, tsz, h - 4);
    g.setColour (over ? col::woodLight.brighter (0.2f) : col::woodLight);
    g.fillRoundedRectangle (thumb.toFloat(), 3.0f);
}

void NaturaLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    drawDisplayBackground (g, juce::Rectangle<float> (0, 0, (float) w, (float) h), 4.0f);
}
void NaturaLookAndFeel::drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) {}
} // namespace ui
