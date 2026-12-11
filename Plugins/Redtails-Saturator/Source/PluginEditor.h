#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "UI/SuiteTheme.h"

#include <array>
#include <memory>

class RedtailsSaturatorEditor : public juce::AudioProcessorEditor,
                                private juce::Timer
{
public:
    explicit RedtailsSaturatorEditor(RedtailsSaturatorProcessor&);
    ~RedtailsSaturatorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class SaturatorLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        explicit SaturatorLookAndFeel(const redtails::theme::PluginTheme& t) : theme(t) {}

        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPosProportional, float rotaryStartAngle,
                              float rotaryEndAngle, juce::Slider& slider) override;

    private:
        redtails::theme::PluginTheme theme;
    };

    void timerCallback() override;
    void toggleDrawer();
    void updateWindowBounds();

    RedtailsSaturatorProcessor& processorRef;
    redtails::theme::PluginTheme theme;
    SaturatorLookAndFeel lookAndFeel;

    // Primary 2 Knobs
    juce::Slider macroDriveSlider;
    juce::Slider mixSlider;
    juce::Label macroDriveLabel;
    juce::Label mixLabel;
    juce::Label warmLegendLabel;
    juce::Label crushedLegendLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> macroDriveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;

    // Slide-Out Pick-Up Drawer (8 Macro Targets)
    juce::TextButton drawerToggleButton { "MACRO TARGETS" };
    juce::TextButton relockMacroButton  { "RE-LOCK" };

    std::array<juce::Slider, RedtailsSaturatorProcessor::kNumMacroTargets> targetSliders;
    std::array<juce::Label, RedtailsSaturatorProcessor::kNumMacroTargets> targetLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               RedtailsSaturatorProcessor::kNumMacroTargets> targetAttachments;

    bool drawerOpen = false;
    float drawerProgress = 0.0f;

    static constexpr int kBaseWidth      = 540;
    static constexpr int kCollapsedHeight = 350;
    static constexpr int kDrawerHeight   = 186;
    static constexpr int kEndcheekWidth  = 22;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsSaturatorEditor)
};
