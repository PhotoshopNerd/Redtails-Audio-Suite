#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/SingleSuiteLookAndFeel.h"
#include "UI/SingleSuiteVisualizers.h"

class SingleTremoloAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit SingleTremoloAudioProcessorEditor(SingleTremoloAudioProcessor&);
    ~SingleTremoloAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int kWidth = 540;
    static constexpr int kCollapsedHeight = 310;
    static constexpr int kExpandedHeight = 420;
    static constexpr int kEndcheekWidth = 26;

    void updateDrawerVisibility();

    SingleTremoloAudioProcessor& processor;
    SingleSuite::SingleSuiteLookAndFeel lookAndFeel;
    SingleSuite::WaveScopeVisualizer visualizer;

    juce::Slider rateSlider, depthSlider, mixSlider;
    juce::Label rateLabel, depthLabel, mixLabel;
    juce::TextButton editButton { "EDIT" };

    // Drawer controls
    juce::ComboBox waveformBox;
    juce::Label waveformLabel;
    juce::Slider stereoSlider;
    juce::Label stereoLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rateAtt, depthAtt, mixAtt, stereoAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> waveAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> drawerAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SingleTremoloAudioProcessorEditor)
};
