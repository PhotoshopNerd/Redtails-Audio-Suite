#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "UI/SuiteTheme.h"

#include <array>
#include <memory>

class RedtailsFilterEditor : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit RedtailsFilterEditor(RedtailsFilterProcessor&);
    ~RedtailsFilterEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class FilterLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        explicit FilterLookAndFeel(const redtails::theme::PluginTheme& t) : theme(t) {}

        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPosProportional, float rotaryStartAngle,
                              float rotaryEndAngle, juce::Slider& slider) override;

        void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                          int buttonX, int buttonY, int buttonW, int buttonH,
                          juce::ComboBox& box) override;

    private:
        redtails::theme::PluginTheme theme;
    };

    class FilterSweepScope : public juce::Component
    {
    public:
        FilterSweepScope(RedtailsFilterProcessor& proc, const redtails::theme::PluginTheme& t)
            : processor(proc), theme(t) {}

        void paint(juce::Graphics& g) override;

    private:
        RedtailsFilterProcessor& processor;
        redtails::theme::PluginTheme theme;
    };

    void timerCallback() override;
    void toggleDrawer();
    void updateWindowBounds();

    RedtailsFilterProcessor& processorRef;
    redtails::theme::PluginTheme theme;
    FilterLookAndFeel lookAndFeel;
    FilterSweepScope sweepScope;

    // Primary 3 Knobs: CUTOFF, RESONANCE, MIX
    juce::Slider cutoffSlider;
    juce::Slider resonanceSlider;
    juce::Slider mixSlider;

    juce::Label cutoffLabel;
    juce::Label resonanceLabel;
    juce::Label mixLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> cutoffAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> resonanceAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;

    // Slide-Out Drawer Controls: FILTER TYPE, ENV SENS, LFO DEPTH, LFO RATE
    juce::TextButton drawerToggleButton { "MODULATION" };

    juce::ComboBox filterTypeBox;
    juce::Slider envSensSlider;
    juce::Slider lfoDepthSlider;
    juce::Slider lfoRateSlider;

    juce::Label filterTypeLabel;
    juce::Label envSensLabel;
    juce::Label lfoDepthLabel;
    juce::Label lfoRateLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> filterTypeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> envSensAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lfoDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lfoRateAttachment;

    bool drawerOpen = false;
    float drawerProgress = 0.0f;

    static constexpr int kBaseWidth       = 560;
    static constexpr int kCollapsedHeight = 350;
    static constexpr int kDrawerHeight    = 132;
    static constexpr int kEndcheekWidth   = 22;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsFilterEditor)
};
