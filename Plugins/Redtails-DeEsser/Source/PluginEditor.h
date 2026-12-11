#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "UI/SuiteTheme.h"

#include <array>
#include <memory>

class RedtailsDeEsserEditor : public juce::AudioProcessorEditor,
                              private juce::Timer
{
public:
    explicit RedtailsDeEsserEditor(RedtailsDeEsserProcessor&);
    ~RedtailsDeEsserEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class DeEsserLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        explicit DeEsserLookAndFeel(const redtails::theme::PluginTheme& t) : theme(t) {}

        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPosProportional, float rotaryStartAngle,
                              float rotaryEndAngle, juce::Slider& slider) override;

    private:
        redtails::theme::PluginTheme theme;
    };

    void timerCallback() override;
    void toggleDrawer();
    void updateWindowBounds();

    RedtailsDeEsserProcessor& processorRef;
    redtails::theme::PluginTheme theme;
    DeEsserLookAndFeel lookAndFeel;

    // Primary 2 Knobs
    juce::Slider macroSibilanceSlider;
    juce::Slider mixSlider;
    juce::Label macroSibilanceLabel;
    juce::Label mixLabel;
    juce::Label gentleLegendLabel;
    juce::Label crispLegendLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> macroSibilanceAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;

    // Slide-Out Pick-Up Drawer (8 Macro Targets)
    juce::TextButton drawerToggleButton { "MACRO TARGETS" };
    juce::TextButton relockMacroButton  { "RE-LOCK" };

    std::array<juce::Slider, RedtailsDeEsserProcessor::kNumMacroTargets> targetSliders;
    std::array<juce::Label, RedtailsDeEsserProcessor::kNumMacroTargets> targetLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               RedtailsDeEsserProcessor::kNumMacroTargets> targetAttachments;

    bool drawerOpen = false;
    float drawerProgress = 0.0f;

    static constexpr int kBaseWidth       = 540;
    static constexpr int kCollapsedHeight = 350;
    static constexpr int kDrawerHeight    = 186;
    static constexpr int kEndcheekWidth   = 22;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsDeEsserEditor)
};
