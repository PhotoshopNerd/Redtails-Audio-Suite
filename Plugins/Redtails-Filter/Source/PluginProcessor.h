#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "DSP/QuadratureLFO.h"
#include "DSP/DynamicsCore.h"
#include "DSP/SidechainBiquad.h"
#include "DSP/MidiCCMapper.h"

#include <array>
#include <atomic>
#include <cmath>

class RedtailsFilterProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kScopePoints = 128;

    RedtailsFilterProcessor();
    ~RedtailsFilterProcessor() override = default;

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

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    // Lock-free telemetry accessors for UI visualizer
    void copyScopeHistory(std::array<float, kScopePoints>& envOut,
                          std::array<float, kScopePoints>& cutoffNormOut) const noexcept;
    float getCurrentModulatedCutoffHz() const noexcept { return currentModCutoffHz.load(std::memory_order_relaxed); }
    float getCurrentResonanceQ() const noexcept { return currentResonanceQ.load(std::memory_order_relaxed); }
    int getCurrentFilterTypeIndex() const noexcept { return static_cast<int>(filterTypeParam->load()); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void pushScopePoint(float envPeak, float cutoffHz) noexcept;

    juce::AudioProcessorValueTreeState apvts;

    // Shared DSP primitives
    redtails::dsp::StereoResonantSVF resonantFilter;
    redtails::dsp::QuadratureLFO lfo;
    redtails::dsp::BallisticsEnvelope envelopeFollower;
    redtails::dsp::MidiCCMapper midiCCMapper;

    // Smoothed parameter values
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothCutoffHz;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothResonanceQ;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothMix;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothEnvSens;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothLfoDepth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothLfoRateHz;

    // Cached atomic parameter pointers
    std::atomic<float>* cutoffParam     = nullptr;
    std::atomic<float>* resonanceParam  = nullptr;
    std::atomic<float>* mixParam        = nullptr;
    std::atomic<float>* filterTypeParam = nullptr;
    std::atomic<float>* envSensParam    = nullptr;
    std::atomic<float>* lfoDepthParam   = nullptr;
    std::atomic<float>* lfoRateParam    = nullptr;

    // Lock-free scope ring buffer (audio silhouette + combined envelope/LFO cutoff trace)
    std::array<std::atomic<float>, kScopePoints> envRing {};
    std::array<std::atomic<float>, kScopePoints> cutoffRing {};
    std::atomic<int> ringWriteIndex { 0 };
    std::atomic<float> currentModCutoffHz { 1200.0f };
    std::atomic<float> currentResonanceQ  { 1.8f };

    int scopeDecimationCounter = 0;
    int scopeDecimationPeriod  = 256;
    float pendingEnvPeak       = 0.0f;
    float pendingCutoffSum     = 0.0f;
    int pendingCutoffCount     = 0;

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsFilterProcessor)
};
