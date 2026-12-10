#pragma once
#include <JuceHeader.h>
#include "DSP/MidiCCMapper.h"
#include "DSP/MacroController.h"
#include "DSP/DynamicsCore.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsGateAudioProcessor : public juce::AudioProcessor {
public:
    static constexpr size_t kNumMacroTargets = 8;

    RedtailsGateAudioProcessor();
    ~RedtailsGateAudioProcessor() override;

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
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    SingleSuite::VisualizerFIFO& getEnvFIFO() { return envFIFO; }
    SingleSuite::VisualizerFIFO& getGrFIFO()  { return grFIFO; }
    SingleSuite::MacroController<kNumMacroTargets>& getMacroController() { return macroController; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static SingleSuite::MacroController<kNumMacroTargets>::SpecArray createMacroSpecs();

    SingleSuite::MidiCCMapper midiMapper;
    SingleSuite::MacroController<kNumMacroTargets> macroController;

    SingleSuite::SidechainBiquad scHpfL, scHpfR, scLpfL, scLpfR;
    SingleSuite::StereoLookaheadDelay lookahead;
    SingleSuite::BallisticsEnvelope gainDbSmoother;

    SingleSuite::VisualizerFIFO envFIFO;
    SingleSuite::VisualizerFIFO grFIFO;

    juce::SmoothedValue<float> smoothMix;
    double currentSampleRate = 48000.0;
    bool gateOpen = false;
    int holdCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsGateAudioProcessor)
};
