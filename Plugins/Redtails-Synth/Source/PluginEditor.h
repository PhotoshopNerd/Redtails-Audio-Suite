#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/SingleSuiteLookAndFeel.h"

class RedtailsSynthAudioProcessorEditor : public juce::AudioProcessorEditor {
public:
    explicit RedtailsSynthAudioProcessorEditor(RedtailsSynthAudioProcessor&);
    ~RedtailsSynthAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void configureKnob(juce::Slider& slider, juce::Label& label, const juce::String& text);

    RedtailsSynthAudioProcessor& audioProcessor;
    SingleSuite::SingleSuiteLookAndFeel lookAndFeel;

    juce::Slider masterGainSlider, chorusMixSlider, chorusRateSlider, delayMixSlider;
    juce::Label  masterGainLabel,  chorusMixLabel,  chorusRateLabel,  delayMixLabel;

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Attachment> masterGainAtt, chorusMixAtt, chorusRateAtt, delayMixAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsSynthAudioProcessorEditor)
};
