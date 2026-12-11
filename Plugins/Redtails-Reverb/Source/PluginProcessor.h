#pragma once
#include <JuceHeader.h>
#include "DSP/MidiCCMapper.h"
#include "DSP/MacroController.h"
#include "UI/SingleSuiteVisualizers.h"
#include "ReverbEngines.h"

class RedtailsReverbAudioProcessor : public juce::AudioProcessor {
public:
    static constexpr size_t kNumMacroTargets = 10;

    RedtailsReverbAudioProcessor();
    ~RedtailsReverbAudioProcessor() override;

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
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    SingleSuite::VisualizerFIFO& getWetFIFO() { return wetFIFO; }
    SingleSuite::MacroController<kNumMacroTargets>& getMacroController() { return macroController; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static SingleSuite::MacroController<kNumMacroTargets>::SpecArray createMacroSpecs();

    SingleSuite::MidiCCMapper midiMapper;
    SingleSuite::MacroController<kNumMacroTargets> macroController;
    SingleSuite::VisualizerFIFO wetFIFO;

    ModDelayLine preDelayL, preDelayR;
    PitchFreeDelayTap preDelayTapL, preDelayTapR;
    FDN8Engine fdnEngine;

    juce::SmoothedValue<float> smoothMix;
    double currentSampleRate = 48000.0;
    float hpL = 0.0f, hpR = 0.0f;
    float lpL = 0.0f, lpR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsReverbAudioProcessor)
};
