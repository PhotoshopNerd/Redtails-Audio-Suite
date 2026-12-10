#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/SingleSuiteLookAndFeel.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsEchoAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit RedtailsEchoAudioProcessorEditor(RedtailsEchoAudioProcessor&);
    ~RedtailsEchoAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kWidth = 540;
    static constexpr int kCollapsedHeight = 310;
    static constexpr int kExpandedHeight = 425;
    static constexpr int kEndcheekWidth = 26;

    void updateDrawerVisibility();

    SingleSuite::SingleSuiteLookAndFeel lookAndFeel;
    SingleSuite::EchoTapVisualizer visualizer;

    juce::Slider spaceSlider, repeatsSlider, mixSlider;
    juce::Label spaceLabel, repeatsLabel, mixLabel;
    juce::TextButton editButton { "EDIT" };

    juce::Slider ageSlider, dampingSlider, duckingSlider;
    juce::Label ageLabel, dampingLabel, duckingLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spaceAtt, repAtt, mixAtt, ageAtt, dampAtt, duckAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> drawerAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsEchoAudioProcessorEditor)
};
