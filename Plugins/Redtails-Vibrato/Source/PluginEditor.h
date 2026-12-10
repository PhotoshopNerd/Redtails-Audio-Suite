#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/SingleSuiteLookAndFeel.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsVibratoAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit RedtailsVibratoAudioProcessorEditor(RedtailsVibratoAudioProcessor&);
    ~RedtailsVibratoAudioProcessorEditor() override;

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

    juce::Slider rateSlider, depthSlider, mixSlider;
    juce::Label rateLabel, depthLabel, mixLabel;
    juce::TextButton editButton { "EDIT" };

    juce::ComboBox waveformBox;
    juce::Label waveformLabel;
    juce::Slider stereoSlider, toneSlider;
    juce::Label stereoLabel, toneLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rateAtt, depthAtt, mixAtt, stereoAtt, toneAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> waveAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> drawerAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsVibratoAudioProcessorEditor)
};
