#pragma once
#include <JuceHeader.h>
#include <atomic>
#include <array>
#include "DSP/MidiCCMapper.h"
#include "DSP/FX/DelayEngine.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsDelayAudioProcessor : public juce::AudioProcessor {
public:
    static constexpr int kNumSyncDivisions = 11;
    static const juce::StringArray& getSyncDivisionLabels();
    static float getSyncDivisionBeats(int index) noexcept;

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
    float computeActiveDelayMs(double hostBpm) const noexcept;

    SingleSuite::MidiCCMapper midiMapper;
    SingleSuite::FX::DelayEngine delayEngine;
    SingleSuite::VisualizerFIFO audioFIFO;

    double lastKnownBpm = 120.0;

    std::atomic<float> vizDelayMs  { 500.0f };
    std::atomic<float> vizFeedback { 0.45f };
    std::atomic<bool>  vizPingPong { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsDelayAudioProcessor)
};
