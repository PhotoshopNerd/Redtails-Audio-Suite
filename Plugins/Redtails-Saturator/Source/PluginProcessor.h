#pragma once
#include <JuceHeader.h>
#include "DSP/MidiCCMapper.h"
#include "DSP/MacroController.h"
#include "DSP/DynamicsCore.h"
#include "DSP/OnePoleFilter.h"
#include "UI/SingleSuiteVisualizers.h"

#include <array>

class RedtailsSaturatorAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr size_t kNumMacroTargets = 8;

    enum TargetIndex : size_t
    {
        kDriveDb = 0,
        kEvenBias,
        kOddClip,
        kPreTilt,
        kLowBump,
        kHighDamp,
        kOutputDb,
        kAutoGain
    };

    RedtailsSaturatorAudioProcessor();
    ~RedtailsSaturatorAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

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

    SingleSuite::VisualizerFIFO& getEnvFIFO() noexcept { return envFIFO; }
    SingleSuite::VisualizerFIFO& getGrFIFO()  noexcept { return grFIFO; }
    SingleSuite::MacroController<kNumMacroTargets>& getMacroController() noexcept { return macroController; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static SingleSuite::MacroController<kNumMacroTargets>::SpecArray createMacroSpecs();

    float processWaveshaper4x(size_t ch, float sample, float driveLin,
                              float evenBias, float oddClip) noexcept;

    SingleSuite::MidiCCMapper midiMapper;
    SingleSuite::MacroController<kNumMacroTargets> macroController;

    // 4x polyphase IIR oversamplers (L/R)
    std::array<SingleSuite::TruePeakOversampler4x, 2> oversamplers;

    // Pre-tilt, head-bump, 4x DC blocker, and post high-damp filters
    std::array<SingleSuite::OnePoleLP, 2> preTiltLP;
    std::array<SingleSuite::OnePoleHP, 2> preTiltHP;
    std::array<SingleSuite::OnePoleLP, 2> lowBumpLP;
    std::array<SingleSuite::OnePoleHP, 2> lowBumpHP;
    std::array<SingleSuite::OnePoleHP, 2> dcBlocker4x;
    std::array<SingleSuite::OnePoleLP, 2> postHighDampLP;

    // Smoothed parameter values
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothDriveDb;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothEvenBias;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothOddClip;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothPreTiltDb;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothLowBumpDb;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothHighDampHz;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothOutputDb;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothAutoGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothMix;

    // Cached atomic parameter pointers
    std::atomic<float>* mixParam = nullptr;
    std::array<std::atomic<float>*, kNumMacroTargets> targetParams {};

    SingleSuite::VisualizerFIFO envFIFO;
    SingleSuite::VisualizerFIFO grFIFO;

    double currentSampleRate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsSaturatorAudioProcessor)
};
