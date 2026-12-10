#pragma once
#include <JuceHeader.h>
#include "DSP/MidiCCMapper.h"
#include "DSP/QuadratureLFO.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsTremoloAudioProcessor : public juce::AudioProcessor {
public:
    RedtailsTremoloAudioProcessor();
    ~RedtailsTremoloAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    SingleSuite::VisualizerFIFO& getAudioFIFO() { return audioFIFO; }
    SingleSuite::VisualizerFIFO& getModFIFO()   { return modFIFO; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    SingleSuite::MidiCCMapper midiMapper;
    SingleSuite::QuadratureLFO lfo;
    SingleSuite::VisualizerFIFO audioFIFO;
    SingleSuite::VisualizerFIFO modFIFO;

    juce::SmoothedValue<float> smoothRate;
    juce::SmoothedValue<float> smoothDepth;
    juce::SmoothedValue<float> smoothMix;
    juce::SmoothedValue<float> smoothStereoPhase;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsTremoloAudioProcessor)
};
