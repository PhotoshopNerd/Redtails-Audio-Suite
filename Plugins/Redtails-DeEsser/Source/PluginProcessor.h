#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "DSP/DynamicsCore.h"
#include "DSP/SidechainBiquad.h"
#include "DSP/MacroController.h"
#include "DSP/MidiCCMapper.h"
#include "UI/DynamicsScopeVisualizer.h"

#include <array>
#include <atomic>

class RedtailsDeEsserProcessor : public juce::AudioProcessor,
                                 public juce::AudioProcessorValueTreeState::Listener
{
public:
    static constexpr int kNumMacroTargets = 8;

    enum TargetIndex
    {
        kCenterFreq = 0,
        kBandwidthQ,
        kThresholdDb,
        kRatio,
        kAttackMs,
        kReleaseMs,
        kLookaheadMs,
        kMaxRangeDb
    };

    RedtailsDeEsserProcessor();
    ~RedtailsDeEsserProcessor() override;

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
    float getCurrentGainReductionDb() const noexcept { return currentGrDb.load(std::memory_order_relaxed); }

    static const std::array<juce::String, kNumMacroTargets>& getTargetParamIDs();
    static const std::array<juce::String, kNumMacroTargets>& getTargetLabels();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void configureMacroCurves();
    void applyMacroToTargets(float macroNormalized);

    juce::AudioProcessorValueTreeState apvts;

    // Shared DSP primitives
    std::array<redtails::dsp::SidechainBiquad, 2> sidechainDetectors;
    std::array<redtails::dsp::SidechainBiquad, 2> splitLowFilters;
    redtails::dsp::StereoLookaheadDelay lookaheadDelay;
    redtails::dsp::BallisticsEnvelope detectorEnvelope;

    // Macro controller & MIDI CC mapper
    redtails::dsp::MacroController<kNumMacroTargets> macroController;
    redtails::dsp::MidiCCMapper midiCCMapper;
    std::atomic<bool> isApplyingMacro { false };

    // Smoothed parameter values
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothCenterFreqHz;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothBandwidthQ;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothThresholdDb;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothRatio;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothAttackMs;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothReleaseMs;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothLookaheadMs;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothMaxRangeDb;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothMix;

    // Cached atomic parameter pointers
    std::atomic<float>* macroSibilanceParam = nullptr;
    std::atomic<float>* mixParam            = nullptr;
    std::array<std::atomic<float>*, kNumMacroTargets> targetParams {};

    // Visualizer bridge (unipolar gain reduction mode)
    redtails::ui::DynamicsScopeVisualizer visualizer;
    std::atomic<float> currentGrDb { 0.0f };
    double currentSampleRate = 44100.0;
    int lastReportedLatencySamples = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsDeEsserProcessor)
};
