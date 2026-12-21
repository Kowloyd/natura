// NATURA — workbench pages: Modulation Matrix, Event Sequencer, Motion Designer, Global, Sample & Analysis.
#include "Panels.h"

using namespace natura;

namespace
{
/** Vertical bar slider bound to a parameter (sequencer step values). */
class ParamBar final : public juce::Component
{
public:
    ParamBar (EditorContext& c, int index, juce::Colour accent) : ctx (c), idx (index)
    {
        slider.setSliderStyle (juce::Slider::LinearBarVertical);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.getProperties().set ("accent", (juce::int64) accent.getARGB());
        slider.onValueChange = [this] { if (auto* p = ctx.proc.param (idx); p && ctx.showInfo) ctx.showInfo (p->getName (40).toUpperCase(), p->getCurrentValueAsText()); };
        slider.addMouseListener (this, false);
        addAndMakeVisible (slider);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (ctx.apvts, ctx.idOf (idx), slider);
    }
    void resized() override { slider.setBounds (getLocalBounds()); }
    void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) showParamMenu (ctx, idx, this); }
private:
    EditorContext& ctx; int idx; juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

//==============================================================================
class MatrixPage final : public juce::Component, private juce::Timer
{
public:
    explicit MatrixPage (EditorContext& c) : ctx (c)
    {
        for (int m = 0; m < kMatrixSlots; ++m)
        {
            Row r;
            r.src = std::make_unique<ParamChoice> (ctx, pid::matrix (m, pid::MSource), "");
            r.dst = std::make_unique<ParamChoice> (ctx, pid::matrix (m, pid::MDest), "");
            r.amt = std::make_unique<ParamKnob> (ctx, pid::matrix (m, pid::MAmount), "", ui::col::global);
            r.pol = std::make_unique<ParamChoice> (ctx, pid::matrix (m, pid::MPolarity), "");
            r.crv = std::make_unique<ParamChoice> (ctx, pid::matrix (m, pid::MCurve), "");
            for (juce::Component* comp : { (juce::Component*) r.src.get(), (juce::Component*) r.dst.get(), (juce::Component*) r.amt.get(), (juce::Component*) r.pol.get(), (juce::Component*) r.crv.get() })
                addAndMakeVisible (comp);
            rows.push_back (std::move (r));
        }
        startTimerHz (15);
    }
    void resized() override
    {
        auto b = getLocalBounds().reduced (6, 22);
        const int colW = (b.getWidth() - 12) / 2, rowH = (b.getHeight()) / 8;
        for (int m = 0; m < kMatrixSlots; ++m)
        {
            auto row = juce::Rectangle<int> (b.getX() + (m / 8) * (colW + 12), b.getY() + (m % 8) * rowH, colW, rowH).reduced (0, 2);
            row.removeFromLeft (24);
            auto& r = rows[(size_t) m];
            r.src->setBounds (row.removeFromLeft (132)); row.removeFromLeft (4);
            r.dst->setBounds (row.removeFromLeft (194)); row.removeFromLeft (4);
            r.amt->setBounds (row.removeFromLeft (36).withSizeKeepingCentre (36, 36).translated (0, 3)); row.removeFromLeft (4);
            r.pol->setBounds (row.removeFromLeft (72)); row.removeFromLeft (4);
            r.crv->setBounds (row);
        }
    }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().reduced (6, 22);
        const int colW = (b.getWidth() - 12) / 2, rowH = b.getHeight() / 8;
        g.setFont (ui::bodyFont (10.0f, true)); g.setColour (ui::col::inkSoft);
        for (int c = 0; c < 2; ++c)
        {
            const int x = b.getX() + c * (colW + 12) + 24;
            g.drawText ("SOURCE", x, 4, 132, 14, juce::Justification::centredLeft);
            g.drawText ("DESTINATION", x + 136, 4, 194, 14, juce::Justification::centredLeft);
            g.drawText ("DEPTH", x + 330, 4, 44, 14, juce::Justification::centred);
            g.drawText ("POLARITY", x + 374, 4, 72, 14, juce::Justification::centredLeft);
            g.drawText ("CURVE", x + 450, 4, 80, 14, juce::Justification::centredLeft);
        }
        for (int m = 0; m < kMatrixSlots; ++m)
        {
            const int x = b.getX() + (m / 8) * (colW + 12), y = b.getY() + (m % 8) * rowH;
            const float v = ctx.proc.engine().matrix().slotOutput (m);
            ui::drawDisplayBackground (g, juce::Rectangle<float> ((float) x, (float) y + 4, 20.0f, (float) rowH - 8), 3.0f);
            g.setColour (ui::col::lcdAccent.withAlpha (juce::jlimit (0.15f, 1.0f, std::abs (v) * 2.0f)));
            g.setFont (ui::lcdFont (11.0f));
            g.drawText (juce::String (m + 1), x, y + 4, 20, rowH - 8, juce::Justification::centred);
        }
    }
private:
    void timerCallback() override { repaint (getLocalBounds().withWidth (40)); repaint (getLocalBounds().withX (getWidth() / 2).withWidth (40)); }
    struct Row { std::unique_ptr<ParamChoice> src, dst, pol, crv; std::unique_ptr<ParamKnob> amt; };
    EditorContext& ctx;
    std::vector<Row> rows;
};

//==============================================================================
class SequencerPage final : public juce::Component, private juce::Timer
{
public:
    explicit SequencerPage (EditorContext& c) : ctx (c)
    {
        using namespace pid;
        const auto accent = ui::col::global;
        on = std::make_unique<ParamToggle> (ctx, seq (SeqOn), "", ParamToggle::Style::Led);
        sync = std::make_unique<ParamToggle> (ctx, seq (SeqSync), "SYNC", ParamToggle::Style::Bat);
        for (int p : { SeqMode, SeqDivision, SeqTrigger }) choices.push_back (std::make_unique<ParamChoice> (ctx, seq (p), juce::String (ParamRegistry::get().def (seq (p)).name).fromFirstOccurrenceOf ("Sequencer ", false, false)));
        const char* names[] { "Rate", "Length", "Swing", "Duration", "Variation", "Root" };
        int k = 0;
        for (int p : { SeqRate, SeqLength, SeqSwing, SeqGate, SeqVariation, SeqRoot }) knobs.push_back (std::make_unique<ParamKnob> (ctx, seq (p), names[k++], accent));
        for (int s = 0; s < kNumSources; ++s)
            targets.push_back (std::make_unique<ParamToggle> (ctx, seq (SeqTarget0 + s), juce::String (kSourceInfo[s].shortName).toUpperCase(), ParamToggle::Style::Push));
        for (int st = 0; st < kSeqSteps; ++st)
        {
            steps.push_back (std::make_unique<ParamToggle> (ctx, seqStep (st, 0), juce::String (st + 1), ParamToggle::Style::Push));
            probs.push_back (std::make_unique<ParamBar> (ctx, seqStep (st, 1), ui::col::lcdDim));
            values.push_back (std::make_unique<ParamBar> (ctx, seqStep (st, 2), ui::col::lcdAccent));
        }
        addAndMakeVisible (*on); addAndMakeVisible (*sync);
        for (auto& x : choices) addAndMakeVisible (*x);
        for (auto& x : knobs) addAndMakeVisible (*x);
        for (auto& x : targets) addAndMakeVisible (*x);
        for (auto& x : steps) addAndMakeVisible (*x);
        for (auto& x : probs) addAndMakeVisible (*x);
        for (auto& x : values) addAndMakeVisible (*x);
        startTimerHz (20);
    }
    void resized() override
    {
        auto b = getLocalBounds().reduced (8, 6);
        auto top = b.removeFromTop (64);
        on->setBounds (top.removeFromLeft (30).withSizeKeepingCentre (26, 26));
        for (auto& c : choices) { c->setBounds (top.removeFromLeft (128).reduced (3, 6)); }
        sync->setBounds (top.removeFromLeft (48));
        for (auto& k : knobs) k->setBounds (top.removeFromLeft (56));
        b.removeFromTop (2);
        auto tg = b.removeFromTop (24);
        tg.removeFromLeft (70);
        const int tw = tg.getWidth() / kNumSources;
        for (auto& t : targets) t->setBounds (tg.removeFromLeft (tw).reduced (2, 0));
        b.removeFromTop (8);
        auto grid = b.withTrimmedLeft (70);
        const int sw = grid.getWidth() / kSeqSteps;
        for (int st = 0; st < kSeqSteps; ++st)
        {
            auto col = grid.removeFromLeft (sw).reduced (3, 0);
            steps[(size_t) st]->setBounds (col.removeFromTop (22));
            col.removeFromTop (4);
            const int h = (col.getHeight() - 4) / 2;
            values[(size_t) st]->setBounds (col.removeFromTop (h)); col.removeFromTop (4);
            probs[(size_t) st]->setBounds (col);
        }
    }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().reduced (8, 6);
        g.setColour (ui::col::ink); g.setFont (ui::bodyFont (10.0f, true));
        g.drawText ("TARGETS", b.getX(), 72, 66, 24, juce::Justification::centredLeft);
        const int gridTop = 6 + 64 + 2 + 24 + 8;
        const int colH = b.getBottom() - gridTop - 26;
        g.drawText ("STEP", b.getX(), gridTop, 66, 22, juce::Justification::centredLeft);
        g.drawText ("VALUE", b.getX(), gridTop + 26, 66, colH / 2, juce::Justification::centredLeft);
        g.drawText ("PROB.", b.getX(), gridTop + 30 + colH / 2, 66, colH / 2, juce::Justification::centredLeft);
        if (current >= 0)
        {
            const auto& r = steps[(size_t) current]->getBounds();
            g.setColour (ui::col::lcdAccent); g.fillRect (r.getX(), r.getY() - 4, r.getWidth(), 3);
        }
    }
private:
    void timerCallback() override { const int c = ctx.proc.engine().sequencer().currentStep.load(); if (c != current) { current = c; repaint(); } }
    EditorContext& ctx;
    std::unique_ptr<ParamToggle> on, sync;
    std::vector<std::unique_ptr<ParamChoice>> choices;
    std::vector<std::unique_ptr<ParamKnob>> knobs;
    std::vector<std::unique_ptr<ParamToggle>> targets, steps;
    std::vector<std::unique_ptr<ParamBar>> probs, values;
    int current = -1;
};

//==============================================================================
/** Draw / edit the movement trajectory. Click: add point, drag: move, double-click / right-click: delete,
    Shift+drag: freehand draw (resampled to 12 points). */
class MotionPad final : public juce::Component, private juce::Timer
{
public:
    explicit MotionPad (EditorContext& c) : ctx (c) { pts = ctx.proc.getMotionPoints(); startTimerHz (30); }
    void setPoints (std::vector<juce::Point<float>> p) { pts = std::move (p); ctx.proc.setMotionPoints (pts); repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        ui::drawDisplayBackground (g, r, 6.0f);
        auto a = area();
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        for (int i = 1; i < 8; ++i) { g.drawVerticalLine ((int) (a.getX() + a.getWidth() * i / 8.0f), a.getY(), a.getBottom()); g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * i / 8.0f), a.getX(), a.getRight()); }
        g.setColour (ui::col::lcdDim); g.setFont (ui::lcdFont (10.0f));
        g.drawText ("FAR", a.toNearestInt().removeFromTop (14), juce::Justification::centred);
        g.drawText ("LISTENER", a.toNearestInt().removeFromBottom (14), juce::Justification::centred);
        g.drawText ("L", a.toNearestInt().removeFromLeft (14), juce::Justification::centred);
        g.drawText ("R", a.toNearestInt().removeFromRight (14), juce::Justification::centred);
        // path
        natura::MotionPath tmp; std::vector<float> xs, ys; for (auto& p : pts) { xs.push_back (p.x); ys.push_back (p.y); }
        tmp.setPoints (xs.data(), ys.data(), (int) pts.size());
        const float smooth = ctx.proc.param (pid::motion (pid::MotSmooth))->getValue();
        juce::Path path;
        for (int i = 0; i <= 200; ++i)
        {
            float x, y; natura::MotionDesigner::positionAt ((float) i / 200.0f, smooth, tmp, x, y);
            const auto p = toScreen ({ x, y });
            if (i == 0) path.startNewSubPath (p); else path.lineTo (p);
        }
        g.setColour (ui::col::lcdText.withAlpha (0.8f)); g.strokePath (path, juce::PathStrokeType (1.6f));
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const auto p = toScreen (pts[i]);
            g.setColour ((int) i == dragging ? ui::col::lcdAccent : ui::col::lcdText);
            g.drawEllipse (p.x - 5, p.y - 5, 10, 10, 1.4f);
            g.setFont (ui::lcdFont (9.0f)); g.drawText (juce::String ((int) i + 1), (int) p.x + 5, (int) p.y - 14, 18, 10, juce::Justification::left);
        }
        const auto& ms = ctx.proc.engine().motionState();
        const auto h = toScreen ({ ms.x, ms.y });
        g.setColour (ui::col::ledOn.withAlpha (0.35f)); g.fillEllipse (h.x - 9, h.y - 9, 18, 18);
        g.setColour (ui::col::ledOn); g.fillEllipse (h.x - 4.5f, h.y - 4.5f, 9, 9);
        if (! freehand.empty()) { juce::Path f; f.startNewSubPath (freehand.front()); for (auto& q : freehand) f.lineTo (q); g.setColour (ui::col::lcdAccent); g.strokePath (f, juce::PathStrokeType (1.2f)); }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isShiftDown()) { freehand = { e.position }; return; }
        dragging = hit (e.position);
        if (e.mods.isPopupMenu() && dragging >= 0 && pts.size() > 2) { pts.erase (pts.begin() + dragging); dragging = -1; commit(); return; }
        if (dragging < 0 && pts.size() < (size_t) kMotionPoints && ! e.mods.isPopupMenu())
        {   // insert after the nearest point
            const auto p = toNorm (e.position);
            size_t best = 0; float bd = 1e9f;
            for (size_t i = 0; i < pts.size(); ++i) { const float d = pts[i].getDistanceFrom (p); if (d < bd) { bd = d; best = i; } }
            pts.insert (pts.begin() + (long) best + 1, p); dragging = (int) best + 1; commit();
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! freehand.empty()) { freehand.push_back (e.position); repaint(); return; }
        if (dragging >= 0) { pts[(size_t) dragging] = toNorm (e.position); commit(); }
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (freehand.size() > 8)
        {   // resample the stroke to 12 evenly spaced points
            std::vector<float> acc { 0.0f };
            for (size_t i = 1; i < freehand.size(); ++i) acc.push_back (acc.back() + freehand[i].getDistanceFrom (freehand[i - 1]));
            std::vector<juce::Point<float>> out;
            for (int k = 0; k < 12; ++k)
            {
                const float target = acc.back() * (float) k / 12.0f;
                size_t j = 1; while (j < acc.size() - 1 && acc[j] < target) ++j;
                const float t = (target - acc[j - 1]) / std::max (1e-3f, acc[j] - acc[j - 1]);
                out.push_back (toNorm (freehand[j - 1] + (freehand[j] - freehand[j - 1]) * t));
            }
            pts = out; commit();
        }
        freehand.clear(); dragging = -1; repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { const int h = hit (e.position); if (h >= 0 && pts.size() > 2) { pts.erase (pts.begin() + h); commit(); } }
private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (16.0f); }
    juce::Point<float> toScreen (juce::Point<float> n) const { auto a = area(); return { a.getCentreX() + n.x * a.getWidth() * 0.5f, a.getCentreY() - n.y * a.getHeight() * 0.5f }; }
    juce::Point<float> toNorm (juce::Point<float> s) const { auto a = area(); return { juce::jlimit (-1.0f, 1.0f, (s.x - a.getCentreX()) / (a.getWidth() * 0.5f)), juce::jlimit (-1.0f, 1.0f, (a.getCentreY() - s.y) / (a.getHeight() * 0.5f)) }; }
    int hit (juce::Point<float> s) const { for (size_t i = 0; i < pts.size(); ++i) if (toScreen (pts[i]).getDistanceFrom (s) < 9.0f) return (int) i; return -1; }
    void commit() { ctx.proc.setMotionPoints (pts); repaint(); }
    void timerCallback() override { repaint(); }
    EditorContext& ctx;
    std::vector<juce::Point<float>> pts, freehand;
    int dragging = -1;
};

class MotionPage final : public juce::Component
{
public:
    explicit MotionPage (EditorContext& c) : ctx (c), pad (c)
    {
        addAndMakeVisible (pad);
        sync = std::make_unique<ParamToggle> (ctx, pid::motion (pid::MotSync), "SYNC", ParamToggle::Style::Bat);
        length = std::make_unique<ParamKnob> (ctx, pid::motion (pid::MotLength), "Beats", ui::col::global);
        rate = std::make_unique<ParamKnob> (ctx, pid::motion (pid::MotRate), "Time", ui::col::global);
        smooth = std::make_unique<ParamKnob> (ctx, pid::motion (pid::MotSmooth), "Smooth", ui::col::global);
        for (juce::Component* comp : { (juce::Component*) sync.get(), (juce::Component*) length.get(), (juce::Component*) rate.get(), (juce::Component*) smooth.get() }) addAndMakeVisible (comp);
        const char* names[] { "CIRCLE", "FIGURE 8", "FLY-BY", "ZIG-ZAG", "RANDOM" };
        for (int i = 0; i < 5; ++i)
        {
            auto* b = shapes.add (new juce::TextButton (names[i]));
            b->onClick = [this, i] { pad.setPoints (shape (i)); };
            addAndMakeVisible (b);
        }
        help.setText ("Click: add point   Drag: move   Double/right-click: delete   Shift+drag: draw freehand.\n"
                      "Used by DOPPLER MOTION (trajectory: Motion Path), SPATIAL MOTION (Follow Motion) and the matrix sources Motion X / Y / Speed.",
                      juce::dontSendNotification);
        help.setFont (ui::bodyFont (11.0f)); help.setColour (juce::Label::textColourId, ui::col::inkSoft);
        help.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (help);
    }
    void resized() override
    {
        auto b = getLocalBounds().reduced (8, 6);
        pad.setBounds (b.removeFromLeft (b.getHeight() + 120));
        b.removeFromLeft (12);
        auto row = b.removeFromTop (70);
        sync->setBounds (row.removeFromLeft (52)); length->setBounds (row.removeFromLeft (60)); rate->setBounds (row.removeFromLeft (60)); smooth->setBounds (row.removeFromLeft (60));
        b.removeFromTop (8);
        auto br = b.removeFromTop (30);
        for (auto* s : shapes) { s->setBounds (br.removeFromLeft (92).reduced (2, 0)); }
        b.removeFromTop (12);
        help.setBounds (b.removeFromTop (90));
    }
private:
    static std::vector<juce::Point<float>> shape (int i)
    {
        std::vector<juce::Point<float>> p;
        juce::Random r;
        for (int k = 0; k < 12; ++k)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) k / 12.0f;
            switch (i)
            {
                case 0: p.push_back ({ 0.8f * std::sin (a), 0.8f * std::cos (a) }); break;
                case 1: p.push_back ({ 0.85f * std::sin (a), 0.6f * std::sin (2.0f * a) }); break;
                case 2: p.push_back ({ -0.95f + 1.9f * (float) k / 11.0f, 0.35f }); break;
                case 3: p.push_back ({ -0.9f + 1.8f * (float) k / 11.0f, (k % 2 ? 0.7f : -0.5f) }); break;
                default: p.push_back ({ r.nextFloat() * 1.8f - 0.9f, r.nextFloat() * 1.8f - 0.9f }); break;
            }
        }
        return p;
    }
    EditorContext& ctx;
    MotionPad pad;
    std::unique_ptr<ParamToggle> sync;
    std::unique_ptr<ParamKnob> length, rate, smooth;
    juce::OwnedArray<juce::TextButton> shapes;
    juce::Label help;
};

//==============================================================================
class GlobalPage final : public juce::Component
{
public:
    explicit GlobalPage (EditorContext& c) : ctx (c)
    {
        using namespace pid;
        for (auto* s : { &lfo1, &lfo2, &rnd, &syn }) addAndMakeVisible (*s);
        auto addLfo = [this] (SectionBox& box, int shape, int rate, int sync, int div, int depth)
        {
            juce::ignoreUnused (box);
            items.push_back (std::make_unique<ParamChoice> (ctx, global (shape), "Shape"));
            items.push_back (std::make_unique<ParamChoice> (ctx, global (div), "Division"));
            items.push_back (std::make_unique<ParamToggle> (ctx, global (sync), "SYNC", ParamToggle::Style::Bat));
            items.push_back (std::make_unique<ParamKnob> (ctx, global (rate), "Rate", ui::col::global));
            items.push_back (std::make_unique<ParamKnob> (ctx, global (depth), "Depth", ui::col::global));
        };
        addLfo (lfo1, GLfo1Shape, GLfo1Rate, GLfo1Sync, GLfo1Division, GLfo1Depth);
        addLfo (lfo2, GLfo2Shape, GLfo2Rate, GLfo2Sync, GLfo2Division, GLfo2Depth);
        items.push_back (std::make_unique<ParamKnob> (ctx, global (RandomRate), "Rate", ui::col::global));
        items.push_back (std::make_unique<ParamKnob> (ctx, global (RandomSmooth), "Smooth", ui::col::global));
        items.push_back (std::make_unique<ParamToggle> (ctx, global (PureSynthesis), "PURE", ParamToggle::Style::Bat));
        items.push_back (std::make_unique<ParamKnob> (ctx, global (HybridBlend), "Hybrid", ui::col::global));
        items.push_back (std::make_unique<ParamKnob> (ctx, global (PitchBendRange), "Bend Rng", ui::col::global));
        for (auto& i : items) addAndMakeVisible (*i);
        note.setText ("NATURAL bus = dry sources.  CINEMATIC bus = FX sends through the master rack.  Both run simultaneously "
                      "(levels in the header).  PURE enables the procedural engines; HYBRID crossfades them against the sample layer.",
                      juce::dontSendNotification);
        note.setFont (ui::bodyFont (11.0f)); note.setColour (juce::Label::textColourId, ui::col::inkSoft);
        note.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (note);
    }
    void resized() override
    {
        auto b = getLocalBounds().reduced (8, 6);
        auto top = b.removeFromTop (160);
        const int w = (top.getWidth() - 24) / 4;
        lfo1.setBounds (top.removeFromLeft (w + 60)); top.removeFromLeft (8);
        lfo2.setBounds (top.removeFromLeft (w + 60)); top.removeFromLeft (8);
        rnd.setBounds (top.removeFromLeft (w - 80)); top.removeFromLeft (8);
        syn.setBounds (top);
        auto lay = [this] (SectionBox& box, int from, int count)
        {
            auto r = box.getBounds().reduced (6, 0).withTrimmedTop (22);
            if (count == 5)
            {
                auto left = r.removeFromLeft (110);
                items[(size_t) from]->setBounds (left.removeFromTop (40)); items[(size_t) from + 1]->setBounds (left.removeFromTop (40));
                items[(size_t) from + 2]->setBounds (left.removeFromTop (48).withSizeKeepingCentre (44, 48));
                std::vector<juce::Component*> k { items[(size_t) from + 3].get(), items[(size_t) from + 4].get() };
                flowLayout (r, k, 60, 66);
            }
            else
            {
                std::vector<juce::Component*> k; for (int i = 0; i < count; ++i) k.push_back (items[(size_t) (from + i)].get());
                flowLayout (r, k, 64, 66);
            }
        };
        lay (lfo1, 0, 5); lay (lfo2, 5, 5); lay (rnd, 10, 2); lay (syn, 12, 3);
        b.removeFromTop (10);
        note.setBounds (b.removeFromTop (60));
    }
private:
    EditorContext& ctx;
    SectionBox lfo1 { "GLOBAL LFO 1" }, lfo2 { "GLOBAL LFO 2" }, rnd { "RANDOM GENERATOR" }, syn { "SYNTHESIS MODE" };
    std::vector<std::unique_ptr<juce::Component>> items;
    juce::Label note;
};

//==============================================================================
class AnalysisView final : public juce::Component
{
public:
    explicit AnalysisView (EditorContext& c) : ctx (c) {}
    void paint (juce::Graphics& g) override
    {
        ui::drawDisplayBackground (g, getLocalBounds().toFloat(), 5.0f);
        const auto& a = ctx.proc.analysis();
        auto r = getLocalBounds().reduced (10, 8);
        g.setFont (ui::lcdFont (11.0f));
        if (! a.valid) { g.setColour (ui::col::lcdDim); g.drawFittedText ("Load a WAV / AIFF / FLAC recording to analyse it.\nResults guide the procedural engines (envelope, spectrum, rhythm).", r, juce::Justification::centred, 3); return; }
        g.setColour (ui::col::lcdText);
        g.drawFittedText (juce::String (a.summary), r.removeFromTop (28), juce::Justification::topLeft, 2, 0.7f);
        auto env = r.removeFromTop (r.getHeight() - 34).toFloat();
        juce::Path p; p.startNewSubPath (env.getX(), env.getBottom());
        for (size_t i = 0; i < a.envelope.size(); ++i) p.lineTo (env.getX() + env.getWidth() * (float) i / (float) a.envelope.size(), env.getBottom() - env.getHeight() * a.envelope[i]);
        p.lineTo (env.getRight(), env.getBottom()); p.closeSubPath();
        g.setColour (juce::Colour (0xff8C8880).withAlpha (0.5f)); g.fillPath (p);
        g.setColour (ui::col::lcdText); g.strokePath (p, juce::PathStrokeType (1.0f));
        g.setColour (ui::col::lcdAccent.withAlpha (0.7f));
        for (float t : a.onsetTimes) { const float x = env.getX() + env.getWidth() * (float) (t / a.durationSec); g.drawVerticalLine ((int) x, env.getY(), env.getBottom()); }
        auto bands = r.reduced (0, 4).toFloat();
        const float bw = bands.getWidth() / 8.0f;
        static const char* bn[8] { "63", "125", "250", "500", "1K", "2K", "4K", "8K" };
        for (int i = 0; i < 8; ++i)
        {
            const float v = juce::jlimit (0.0f, 1.0f, (a.bandEnergyDb[(size_t) i] + 40.0f) / 40.0f);
            g.setColour (ui::col::lcdText.withAlpha (0.75f));
            g.fillRect (bands.getX() + bw * (float) i + 2.0f, bands.getBottom() - 12.0f - v * (bands.getHeight() - 12.0f), bw * 0.45f, v * (bands.getHeight() - 12.0f));
            g.setColour (ui::col::lcdDim); g.setFont (ui::lcdFont (9.0f));
            g.drawText (bn[i], (int) (bands.getX() + bw * (float) i + bw * 0.5f), (int) bands.getBottom() - 12, (int) (bw * 0.5f), 12, juce::Justification::centredLeft);
        }
    }
private:
    EditorContext& ctx;
};

class SamplePage final : public juce::Component
{
public:
    explicit SamplePage (EditorContext& c) : ctx (c), view (c)
    {
        using namespace pid;
        for (auto* s : { &smpBox, &anaBox }) addAndMakeVisible (*s);
        on = std::make_unique<ParamToggle> (ctx, sample (SmpOn), "", ParamToggle::Style::Led); addAndMakeVisible (*on);
        for (int p : { SmpMode, SmpOutput }) { choices.push_back (std::make_unique<ParamChoice> (ctx, sample (p), juce::String (ParamRegistry::get().def (sample (p)).name).fromFirstOccurrenceOf ("Sample ", false, false))); addAndMakeVisible (*choices.back()); }
        for (int p : { SmpKeyTrack, SmpLoop }) { toggles.push_back (std::make_unique<ParamToggle> (ctx, sample (p), p == SmpLoop ? "LOOP" : "KEY", ParamToggle::Style::Bat)); addAndMakeVisible (*toggles.back()); }
        const std::pair<int, const char*> ks[] { { SmpLevel, "Level" }, { SmpPan, "Pan" }, { SmpPitch, "Pitch" }, { SmpStart, "Start" }, { SmpFxSend, "FX Send" },
                                                 { SmpAttack, "Attack" }, { SmpDecay, "Decay" }, { SmpSustain, "Sustain" }, { SmpRelease, "Release" },
                                                 { SmpGrainPos, "Position" }, { SmpGrainSize, "Size" }, { SmpGrainDensity, "Density" }, { SmpGrainSpray, "Spray" } };
        for (auto& [p, l] : ks) { knobs.push_back (std::make_unique<ParamKnob> (ctx, sample (p), l, ui::col::sourceAccent (6))); addAndMakeVisible (*knobs.back()); }
        for (auto* b : { &loadSmp, &loadIr, &clearIr, &toEnv, &toSpec, &toRhythm }) addAndMakeVisible (*b);
        addAndMakeVisible (smpName); addAndMakeVisible (irName); addAndMakeVisible (view);
        loadSmp.onClick = [this] { choose (false); };
        loadIr.onClick = [this] { choose (true); };
        clearIr.onClick = [this] { ctx.proc.clearImpulseResponse(); refresh(); };
        toEnv.onClick = [this] { ctx.proc.applyAnalysisToSource (ctx.selectedSource, 0); };
        toSpec.onClick = [this] { ctx.proc.applyAnalysisToSource (ctx.selectedSource, 1); };
        toRhythm.onClick = [this] { ctx.proc.applyAnalysisToSource (ctx.selectedSource, 2); };
        refresh();
    }
    void resized() override
    {
        auto b = getLocalBounds().reduced (8, 6);
        smpBox.setBounds (b.removeFromLeft (560)); b.removeFromLeft (8); anaBox.setBounds (b);
        auto s = smpBox.getBounds().reduced (6, 0).withTrimmedTop (22);
        auto top = s.removeFromTop (40);
        on->setBounds (top.removeFromLeft (30).withSizeKeepingCentre (26, 26));
        loadSmp.setBounds (top.removeFromLeft (110).reduced (2, 6));
        smpName.setBounds (top.removeFromLeft (190).reduced (2, 6));
        for (auto& c : choices) c->setBounds (top.removeFromLeft (100).reduced (2, 0));
        auto row2 = s.removeFromTop (44);
        for (auto& t : toggles) t->setBounds (row2.removeFromLeft (48));
        loadIr.setBounds (row2.removeFromLeft (90).reduced (2, 8)); clearIr.setBounds (row2.removeFromLeft (70).reduced (2, 8));
        irName.setBounds (row2.reduced (2, 8));
        std::vector<juce::Component*> k; for (auto& x : knobs) k.push_back (x.get());
        flowLayout (s, k, 60, 64);
        auto a = anaBox.getBounds().reduced (6, 0).withTrimmedTop (22);
        auto btn = a.removeFromBottom (30);
        const int bw = btn.getWidth() / 3;
        toEnv.setBounds (btn.removeFromLeft (bw).reduced (2, 2)); toSpec.setBounds (btn.removeFromLeft (bw).reduced (2, 2)); toRhythm.setBounds (btn.reduced (2, 2));
        a.removeFromBottom (4);
        view.setBounds (a);
    }
private:
    void refresh()
    {
        smpName.setText (ctx.proc.sampleName().isEmpty() ? "no sample loaded" : ctx.proc.sampleName(), "SAMPLE");
        irName.setText (ctx.proc.irName().isEmpty() ? "procedural IR" : ctx.proc.irName(), "CONVOLUTION IR");
        view.repaint();
    }
    void choose (bool ir)
    {
        chooser = std::make_unique<juce::FileChooser> (ir ? "Load impulse response" : "Load sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, ir] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            const bool ok = ir ? ctx.proc.loadImpulseResponse (f) : ctx.proc.loadSample (f);
            if (! ok) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "NATURA", "Could not read " + f.getFileName());
            refresh();
        });
    }
    EditorContext& ctx;
    SectionBox smpBox { "SAMPLE / HYBRID LAYER" }, anaBox { "AUDIO REFERENCE ANALYSIS" };
    std::unique_ptr<ParamToggle> on;
    std::vector<std::unique_ptr<ParamChoice>> choices;
    std::vector<std::unique_ptr<ParamToggle>> toggles;
    std::vector<std::unique_ptr<ParamKnob>> knobs;
    juce::TextButton loadSmp { "LOAD SAMPLE" }, loadIr { "LOAD IR" }, clearIr { "CLEAR IR" };
    juce::TextButton toEnv { "> SOURCE ENVELOPE" }, toSpec { "> SOURCE SPECTRUM" }, toRhythm { "> SOURCE RHYTHM" };
    LcdLabel smpName, irName;
    AnalysisView view;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace

//==============================================================================
Workbench::Workbench (EditorContext& c) : PanelBase (c, "WORKBENCH", ui::col::global)
{
    const char* names[] { "MOD MATRIX", "EVENT SEQUENCER", "MOTION DESIGNER", "GLOBAL / RANDOM", "SAMPLE & ANALYSIS" };
    for (int i = 0; i < 5; ++i)
    {
        auto* t = tabs.add (new juce::TextButton (names[i]));
        t->setClickingTogglesState (false);
        t->onClick = [this, i] { showPage (i); };
        addAndMakeVisible (t);
    }
    pages.add (new MatrixPage (ctx)); pages.add (new SequencerPage (ctx)); pages.add (new MotionPage (ctx));
    pages.add (new GlobalPage (ctx)); pages.add (new SamplePage (ctx));
    for (auto* p : pages) addChildComponent (p);
    showPage (0);
}

void Workbench::showPage (int p)
{
    page = p;
    for (int i = 0; i < pages.size(); ++i) { pages[i]->setVisible (i == p); tabs[i]->setToggleState (i == p, juce::dontSendNotification); }
}

void Workbench::resized()
{
    auto h = getLocalBounds().removeFromTop (kHeader).withTrimmedLeft (130).reduced (4, 3);
    const int tw = h.getWidth() / tabs.size();
    for (auto* t : tabs) t->setBounds (h.removeFromLeft (tw).reduced (2, 0));
    auto b = getLocalBounds().withTrimmedTop (kHeader + 4).reduced (6, 4);
    for (auto* p : pages) p->setBounds (b);
}
