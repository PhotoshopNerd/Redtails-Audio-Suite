#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "DSP/DynamicsCore.h"
#include "DSP/OnePoleFilter.h"
#include "DSP/MacroController.h"
#include "DSP/MidiCCMapper.h"
#include "UI/DynamicsScopeVisualizer.h"

#include <array>
#include <atomic>
#include <vector>

class RedtailsSaturatorProcessor : public juce::AudioProcessor,
                                   public juce::AudioProcessorValueTreeState::Listener
{
public:
    static constexpr int kNumMacroTargets = 8;

    enum TargetIndex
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

    RedtailsSaturatorProcessor();
    ~RedtailsSaturatorProcessor() override;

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
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void parameterChanged(const juce::String& parameterID, float newValue) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    redtails::ui::DynamicsScopeVisualizer& getVisualizer() noexcept { return visualizer; }

    bool isTargetOverridden(int index) const noexcept;
    void resetAllMacroOverrides();
    float getMacroComputedValue(int index) const noexcept;

    static const std::array<juce::String, kNumMacroTargets>& getTargetParamIDs();
    static const std::array<juce::String, kNumMacroTargets>& getTargetLabels();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void configureMacroCurves();
    void applyMacroToTargets(float macroNormalized);
    float processWaveshaper4x(int channel, float sample, float driveLin,
                              float evenBias, float oddClip) noexcept;

    juce::AudioProcessorValueTreeState apvts;

    // Shared DSP primitives
    std::array<redtails::dsp::TruePeakOversampler4x, 2> oversamplers;
    std::array<redtails::dsp::ClassASaturator, 2> tubeSaturators;

    // Pre-tilt, head-bump, DC blocker, and post-damping filters
    std::array<redtails::dsp::OnePoleLP, 2> preTiltSplitLP;
    std::array<redtails::dsp::OnePoleHP, 2> preTiltSplitHP;
    std::array<redtails::dsp::OnePoleLP, 2> lowBumpLP;
    std::array<redtails::dsp::OnePoleHP, 2> lowBumpHP;
    std::array<redtails::dsp::OnePoleHP, 2> oversampledDcBlocker;
    std::array<redtails::dsp::OnePoleLP, 2> postHighDampLP;

    // Dry delay line to match 4x oversampler latency for phase-accurate parallel mix
    std::array<std::vector<float>, 2> dryDelayBuffer;
    std::array<int, 2> dryDelayWritePos { 0, 0 };
    int oversamplerLatencySamples = 0;

    // Macro controller & MIDI CC mapper
    redtails::dsp::MacroController<kNumMacroTargets> macroController;
    redtails::dsp::MidiCCMapper midiCCMapper;
    std::atomic<bool> isApplyingMacro { false };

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
    std::atomic<float>* macroDriveParam = nullptr;
    std::atomic<float>* mixParam        = nullptr;
    std::array<std::atomic<float>*, kNumMacroTargets> targetParams {};

    // Visualizer bridge (bipolar delta dB mode)
    redtails::ui::DynamicsScopeVisualizer visualizer;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsSaturatorProcessor)
};
