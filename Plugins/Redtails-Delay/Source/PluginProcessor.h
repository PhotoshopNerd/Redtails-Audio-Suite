#pragma once
#include <JuceHeader.h>
#include <atomic>
#include "DSP/MidiCCMapper.h"
#include "DSP/ModDelayLine.h"
#include "DSP/OnePoleFilter.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsDelayAudioProcessor : public juce::AudioProcessor {
public:
    RedtailsDelayAudioProcessor();
    ~RedtailsDelayAudioProcessor() override = default;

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
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    SingleSuite::VisualizerFIFO& getAudioFIFO() { return audioFIFO; }
    std::atomic<float>& getVizDelayMs()   { return vizDelayMs; }
    std::atomic<float>& getVizFeedback()  { return vizFeedback; }
    std::atomic<bool>&  getVizPingPong()  { return vizPingPong; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    SingleSuite::MidiCCMapper midiMapper;
    SingleSuite::ModDelayLine delayL, delayR;
    SingleSuite::PitchFreeDelayTap tapL, tapR;
    SingleSuite::OnePoleHP hpL, hpR;
    SingleSuite::OnePoleLP lpL, lpR;
    SingleSuite::VisualizerFIFO audioFIFO;

    std::atomic<float> vizDelayMs  { 350.0f };
    std::atomic<float> vizFeedback { 0.45f };
    std::atomic<bool>  vizPingPong { false };

    juce::SmoothedValue<float> smoothFeedback;
    juce::SmoothedValue<float> smoothMix;
    double currentSampleRate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsDelayAudioProcessor)
};
