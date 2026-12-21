#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
float lastZoom = 0.75f;   // remembered across editor instances in this session (default 75 %)
}

//==============================================================================
NaturaEditor::Content::Content (EditorContext& ctx, std::function<void (float)> zoomFn)
    : header (ctx, std::move (zoomFn)), detail (ctx), sub (ctx), noise (ctx), fx (ctx), bench (ctx), spectrum (ctx)
{
    addAndMakeVisible (header);
    for (int s = 0; s < natura::kNumSources; ++s) { sources.push_back (std::make_unique<SourcePanel> (ctx, s)); addAndMakeVisible (*sources.back()); }
    for (juce::Component* c : { (juce::Component*) &detail, (juce::Component*) &sub, (juce::Component*) &noise, (juce::Component*) &fx, (juce::Component*) &bench, (juce::Component*) &spectrum })
        addAndMakeVisible (c);
}

void NaturaEditor::Content::paint (juce::Graphics& g)
{
    // recessed instrument chassis between modules
    g.fillAll (ui::col::chassis);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.03f), 0, 0, juce::Colours::black.withAlpha (0.2f), 0, (float) getHeight(), false));
    g.fillAll();
    for (auto* c : getChildren())
    {
        if (! c->isVisible()) continue;
        auto r = c->getBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r.translated (0, 3.0f).expanded (1.0f), 6.0f);
        g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (r.translated (0, 6.0f).expanded (2.0f), 8.0f);
    }
}

void NaturaEditor::Content::resized()
{
    const int gap = 8;
    auto b = getLocalBounds().reduced (gap);
    header.setBounds (b.removeFromTop (90)); b.removeFromTop (gap);
    auto row = b.removeFromTop (380); b.removeFromTop (gap);
    const int sw = (row.getWidth() - 7 * gap) / natura::kNumSources;
    for (auto& s : sources) { s->setBounds (row.removeFromLeft (sw)); row.removeFromLeft (gap); }
    auto mid = b.removeFromTop (330); b.removeFromTop (gap);
    detail.setBounds (mid.removeFromLeft (1092)); mid.removeFromLeft (gap);
    sub.setBounds (mid.removeFromLeft (300)); mid.removeFromLeft (gap);
    noise.setBounds (mid);
    fx.setBounds (b.removeFromTop (290)); b.removeFromTop (gap);
    auto bottom = b;
    bench.setBounds (bottom.removeFromLeft (1092)); bottom.removeFromLeft (gap);
    spectrum.setBounds (bottom);
}

//==============================================================================
NaturaEditor::NaturaEditor (NaturaProcessor& p)
    : AudioProcessorEditor (p), proc (p), ctx { p, p.apvts, {}, {}, 0 }
{
    setLookAndFeel (&laf);   // popup menus inherit it through their target components
    ctx.showInfo = [this] (const juce::String& n, const juce::String& v) { if (content) { content->header.setInfo (n, v); content->spectrum.setInfo (n, v); } };
    ctx.selectSource = [this] (int s) { ctx.selectedSource = s; if (content) content->detail.showSource (s); };
    content = std::make_unique<Content> (ctx, [this] (float z) { setZoom (z); });
    content->setBounds (0, 0, kDesignW, kDesignH);
    wrapper.addAndMakeVisible (*content);
    viewport.setViewedComponent (&wrapper, false);
    viewport.setScrollBarsShown (true, true, true, true);
    viewport.setScrollBarThickness (kScrollbar);
    addAndMakeVisible (viewport);
    logo = juce::ImageCache::getFromMemory (BinaryData::fiftyone3_logo_png, BinaryData::fiftyone3_logo_pngSize);

    setResizable (true, true);
    setResizeLimits (640, 420, 3000, 2200);
    zoom = lastZoom;
    static const float zs[5] { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f };
    for (int i = 0; i < 5; ++i) if (std::abs (zs[i] - zoom) < 0.01f) content->header.setZoomIndex (i);
    setSize ((int) std::round ((kDesignW + 2 * kFrame) * zoom) + kScrollbar, (int) std::round (1200.0f * zoom));
}

NaturaEditor::~NaturaEditor() { setLookAndFeel (nullptr); }

void NaturaEditor::setZoom (float z)
{
    zoom = juce::jlimit (0.5f, 1.5f, z);
    lastZoom = zoom;
    // resize the window to the zoomed design width; height follows the 1800 × 1200 design ratio,
    // limited to the current display so the editor never opens off-screen (content scrolls instead)
    int h = (int) std::round (1200.0f * zoom);
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds())) h = juce::jmin (h, d->userArea.getHeight() - 40);
    setSize ((int) std::round ((kDesignW + 2 * kFrame) * zoom) + kScrollbar, h);
    resized();
}

void NaturaEditor::resized()
{
    const int f = (int) std::round (kFrame * zoom), fb = (int) std::round (kFrameBottom * zoom);
    viewport.setBounds (getLocalBounds().withTrimmedLeft (f).withTrimmedRight (f).withTrimmedTop (f).withTrimmedBottom (fb));
    content->setTransform (juce::AffineTransform::scale (zoom));
    wrapper.setSize ((int) std::ceil (kDesignW * zoom), (int) std::ceil (kDesignH * zoom));
}

void NaturaEditor::paint (juce::Graphics& g)
{
    const float f = kFrame * zoom, fb = kFrameBottom * zoom;
    auto r = getLocalBounds().toFloat();
    // dark natural wood frame: horizontal grain top / bottom, vertical grain on the sides
    ui::drawWood (g, r.withHeight (f), false);
    ui::drawWood (g, r.withTop (r.getBottom() - fb), false);
    ui::drawWood (g, r.withWidth (f).withTrimmedTop (f).withTrimmedBottom (fb), true);
    ui::drawWood (g, r.withLeft (r.getRight() - f).withTrimmedTop (f).withTrimmedBottom (fb), true);
    // joints and bevels
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawLine (0, 0, f, f, 1.2f); g.drawLine (r.getRight(), 0, r.getRight() - f, f, 1.2f);
    g.drawLine (0, r.getBottom(), f, r.getBottom() - fb, 1.2f); g.drawLine (r.getRight(), r.getBottom(), r.getRight() - f, r.getBottom() - fb, 1.2f);
    g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRect (r, 1.0f);
    auto inner = r.withTrimmedLeft (f).withTrimmedRight (f).withTrimmedTop (f).withTrimmedBottom (fb);
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRect (inner.expanded (1.0f), 1.5f);

    // bottom-left engraving
    g.setColour (juce::Colour (0xffE9D9BE).withAlpha (0.55f));
    g.setFont (ui::bodyFont (11.0f * zoom + 2.0f, true).withExtraKerningFactor (0.15f));
    g.drawText ("NATURA  v1.0", juce::Rectangle<float> (f + 6.0f, r.getBottom() - fb, 300.0f * zoom, fb), juce::Justification::centredLeft);
}

void NaturaEditor::paintOverChildren (juce::Graphics& g)
{
    // bottom-right plaque: black display plate, light lettering — "fiftyONE3"
    const float fb = kFrameBottom * zoom, f = kFrame * zoom;
    const float ph = fb * 0.72f, pw = ph * 6.2f;
    auto plate = juce::Rectangle<float> (pw, ph).withPosition ((float) getWidth() - f - pw - 4.0f, (float) getHeight() - fb + (fb - ph) * 0.5f);
    ui::drawDisplayBackground (g, plate, ph * 0.22f);
    ui::drawScrew (g, { plate.getX() + ph * 0.32f, plate.getCentreY() }, ph * 0.13f, 0.6f);
    ui::drawScrew (g, { plate.getRight() - ph * 0.32f, plate.getCentreY() }, ph * 0.13f, 1.7f);
    auto in = plate.reduced (ph * 0.62f, ph * 0.16f);
    if (logo.isValid())
    {
        auto lr = in.removeFromLeft (in.getHeight() * (float) logo.getWidth() / (float) logo.getHeight());
        g.setOpacity (0.92f);
        g.drawImage (logo, lr, juce::RectanglePlacement::centred);
        g.setOpacity (1.0f);
        in.removeFromLeft (ph * 0.22f);
    }
    g.setColour (ui::col::lcdText);
    g.setFont (ui::titleFont (ph * 0.56f).withExtraKerningFactor (0.06f));
    g.drawFittedText ("fiftyONE3", in.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}
