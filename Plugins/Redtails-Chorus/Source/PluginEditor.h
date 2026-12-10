#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/SingleSuiteLookAndFeel.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsChorusAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit RedtailsChorusAudioProcessorEditor(RedtailsChorusAudioProcessor&);
    ~RedtailsChorusAudioProcessorEditor() override;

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

    juce::Slider depthSlider, rateSlider, mixSlider;
    juce::Label depthLabel, rateLabel, mixLabel;
    juce::TextButton editButton { "EDIT" };

    juce::ComboBox voicesBox;
    juce::Label voicesLabel;
    juce::Slider spreadSlider, hpSlider, toneSlider;
    juce::Label spreadLabel, hpLabel, toneLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> depthAtt, rateAtt, mixAtt, spreadAtt, hpAtt, toneAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> voicesAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> drawerAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsChorusAudioProcessorEditor)
};
