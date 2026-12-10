#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/SingleSuiteLookAndFeel.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsPhaserAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit RedtailsPhaserAudioProcessorEditor(RedtailsPhaserAudioProcessor&);
    ~RedtailsPhaserAudioProcessorEditor() override;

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

    juce::Slider sweepSlider, feedbackSlider, mixSlider;
    juce::Label sweepLabel, feedbackLabel, mixLabel;
    juce::TextButton editButton { "EDIT" };

    juce::ComboBox stagesBox;
    juce::Label stagesLabel;
    juce::Slider rateSlider, centerSlider;
    juce::Label rateLabel, centerLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sweepAtt, fbAtt, mixAtt, rateAtt, centerAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> stagesAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> drawerAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsPhaserAudioProcessorEditor)
};
