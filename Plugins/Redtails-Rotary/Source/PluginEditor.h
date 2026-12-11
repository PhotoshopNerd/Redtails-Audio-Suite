#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "UI/SuiteTheme.h"

#include <array>
#include <memory>

class RedtailsRotaryEditor : public juce::AudioProcessorEditor,
                             private juce::Timer
{
public:
    explicit RedtailsRotaryEditor(RedtailsRotaryProcessor&);
    ~RedtailsRotaryEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class RotaryLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        explicit RotaryLookAndFeel(const redtails::theme::PluginTheme& t) : theme(t) {}

        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPosProportional, float rotaryStartAngle,
                              float rotaryEndAngle, juce::Slider& slider) override;

    private:
        redtails::theme::PluginTheme theme;
    };

    class RotaryBeatScope : public juce::Component
    {
    public:
        RotaryBeatScope(RedtailsRotaryProcessor& proc, const redtails::theme::PluginTheme& t)
            : processor(proc), theme(t) {}

        void paint(juce::Graphics& g) override;

    private:
        RedtailsRotaryProcessor& processor;
        redtails::theme::PluginTheme theme;
    };

    void timerCallback() override;
    void toggleDrawer();
    void updateWindowBounds();

    RedtailsRotaryProcessor& processorRef;
    redtails::theme::PluginTheme theme;
    RotaryLookAndFeel lookAndFeel;
    RotaryBeatScope beatScope;

    // Primary 3 Knobs: SPEED, HORN / DRUM, MIX
    juce::Slider speedSlider;
    juce::Slider hornDrumSlider;
    juce::Slider mixSlider;

    juce::Label speedLabel;
    juce::Label hornDrumLabel;
    juce::Label mixLabel;
    juce::Label choraleLegendLabel;
    juce::Label tremoloLegendLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> speedAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> hornDrumAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;

    // Slide-Out Drawer Controls: BRAKE / RAMP, TUBE DRIVE, MIC SPREAD, CROSSOVER
    juce::TextButton drawerToggleButton { "CABINET" };

    juce::Slider brakeRampSlider;
    juce::Slider tubeDriveSlider;
    juce::Slider micSpreadSlider;
    juce::Slider crossoverSlider;

    juce::Label brakeRampLabel;
    juce::Label tubeDriveLabel;
    juce::Label micSpreadLabel;
    juce::Label crossoverLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> brakeRampAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tubeDriveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> micSpreadAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> crossoverAttachment;

    bool drawerOpen = false;
    float drawerProgress = 0.0f;

    static constexpr int kBaseWidth       = 560;
    static constexpr int kCollapsedHeight = 350;
    static constexpr int kDrawerHeight    = 132;
    static constexpr int kEndcheekWidth   = 22;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsRotaryEditor)
};
