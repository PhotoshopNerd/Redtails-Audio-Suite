#pragma once
#include <JuceHeader.h>
#include <atomic>
#include "DSP/MidiCCMapper.h"
#include "DSP/QuadratureLFO.h"
#include "DSP/ModDelayLine.h"
#include "DSP/OnePoleFilter.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsEchoAudioProcessor : public juce::AudioProcessor {
public:
    RedtailsEchoAudioProcessor();
    ~RedtailsEchoAudioProcessor() override = default;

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
    SingleSuite::QuadratureLFO wowLfo;
    SingleSuite::ModDelayLine delayL, delayR;
    SingleSuite::PitchFreeDelayTap tapL, tapR;
    SingleSuite::OnePoleHP hpL, hpR;
    SingleSuite::OnePoleLP dampL, dampR;
    SingleSuite::VisualizerFIFO audioFIFO;

    std::atomic<float> vizDelayMs  { 420.0f };
    std::atomic<float> vizFeedback { 0.52f };
    std::atomic<bool>  vizPingPong { false };

    juce::SmoothedValue<float> smoothRepeats;
    juce::SmoothedValue<float> smoothMix;
    juce::SmoothedValue<float> smoothAge;
    juce::SmoothedValue<float> smoothDucking;

    float duckEnv = 0.0f;
    float duckAttackCoeff = 0.01f;
    float duckReleaseCoeff = 0.001f;
    double currentSampleRate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsEchoAudioProcessor)
};
