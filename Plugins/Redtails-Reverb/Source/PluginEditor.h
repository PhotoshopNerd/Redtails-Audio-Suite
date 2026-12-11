#pragma once
#include <JuceHeader.h>
#include <array>
#include <memory>
#include "PluginProcessor.h"
#include "UI/SingleSuiteLookAndFeel.h"
#include "TailVisualizer.h"

class RedtailsReverbAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit RedtailsReverbAudioProcessorEditor(RedtailsReverbAudioProcessor& p);
    ~RedtailsReverbAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    static constexpr int kWidth           = 560;
    static constexpr int kCollapsedHeight = 322;
    static constexpr int kExpandedHeight  = 532;
    static constexpr int kEndcheekWidth   = 26;

    void updateDrawerVisibility();
    void refreshOverrideHighlights();
    void timerCallback() override;

    RedtailsReverbAudioProcessor& processor;
    SingleSuite::SingleSuiteLookAndFeel lookAndFeel;
    ReverbTailVisualizer visualizer;

    juce::Slider macroSlider;
    juce::Label macroTitleLabel;
    juce::Label leftEndpointLabel;
    juce::Label rightEndpointLabel;

    juce::Slider mixSlider;
    juce::Label mixLabel;

    juce::TextButton editButton { "EDIT" };
    juce::Label drawerHintLabel;
    juce::TextButton syncButton { "SYNC ALL" };

    std::array<juce::Slider, RedtailsReverbAudioProcessor::kNumMacroTargets> drawerSliders;
    std::array<juce::Label, RedtailsReverbAudioProcessor::kNumMacroTargets> drawerLabels;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> macroAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> drawerAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               RedtailsReverbAudioProcessor::kNumMacroTargets> drawerAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsReverbAudioProcessorEditor)
};
