#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/SingleSuiteLookAndFeel.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsDelayAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit RedtailsDelayAudioProcessorEditor(RedtailsDelayAudioProcessor&);
    ~RedtailsDelayAudioProcessorEditor() override;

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

    juce::Slider timeSlider, feedbackSlider, mixSlider;
    juce::Label timeLabel, feedbackLabel, mixLabel;
    juce::TextButton editButton { "EDIT" };

    juce::TextButton pingPongButton { "PING-PONG" };
    juce::Slider lowCutSlider, highCutSlider;
    juce::Label lowCutLabel, highCutLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> timeAtt, fbAtt, mixAtt, lowAtt, highAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ppAtt, drawerAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsDelayAudioProcessorEditor)
};
