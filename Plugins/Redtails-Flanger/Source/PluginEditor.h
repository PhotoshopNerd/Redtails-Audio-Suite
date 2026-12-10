#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/SingleSuiteLookAndFeel.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsFlangerAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit RedtailsFlangerAudioProcessorEditor(RedtailsFlangerAudioProcessor&);
    ~RedtailsFlangerAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kWidth = 540;
    static constexpr int kCollapsedHeight = 310;
    static constexpr int kExpandedHeight = 425;
    static constexpr int kEndcheekWidth = 26;

    void updateDrawerVisibility();

    SingleSuite::SingleSuiteLookAndFeel lookAndFeel;
    SingleSuite::WaveScopeVisualizer visualizer;

    juce::Slider sweepSlider, jetSlider, mixSlider;
    juce::Label sweepLabel, jetLabel, mixLabel;
    juce::TextButton editButton { "EDIT" };

    juce::Slider rateSlider, manualSlider, stereoSlider;
    juce::Label rateLabel, manualLabel, stereoLabel;
    juce::ComboBox polarityBox;
    juce::Label polarityLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sweepAtt, jetAtt, mixAtt, rateAtt, manualAtt, stereoAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> polarityAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> drawerAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsFlangerAudioProcessorEditor)
};
