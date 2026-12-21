// NATURA — main editor: dark wood frame, scrollable / zoomable modular content, fiftyONE3 plaque.
#pragma once
#include "Panels.h"

class NaturaEditor final : public juce::AudioProcessorEditor
{
public:
    explicit NaturaEditor (NaturaProcessor&);
    ~NaturaEditor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    static constexpr int kDesignW = 1748, kDesignH = 1500;   // modular content (design units)
    static constexpr int kFrame = 20, kFrameBottom = 34, kScrollbar = 12;
    void setZoom (float z);

private:
    class Content final : public juce::Component
    {
    public:
        explicit Content (EditorContext& ctx, std::function<void (float)> zoomFn);
        void paint (juce::Graphics&) override;
        void resized() override;
        HeaderBar header;
        std::vector<std::unique_ptr<SourcePanel>> sources;
        DetailPanel detail;
        SubPanel sub;
        NoisePanel noise;
        FxSection fx;
        Workbench bench;
        SpectrumDisplay spectrum;
    };

    NaturaProcessor& proc;
    ui::NaturaLookAndFeel laf;
    EditorContext ctx;
    std::unique_ptr<Content> content;
    juce::Component wrapper;
    juce::Viewport viewport;
    juce::Image logo;
    float zoom = 0.75f;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NaturaEditor)
};
