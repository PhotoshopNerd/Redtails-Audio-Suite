#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "DSP/ModDelayLine.h"
#include "DSP/QuadratureLFO.h"
#include "DSP/OnePoleFilter.h"
#include "DSP/DynamicsCore.h"
#include "DSP/MidiCCMapper.h"

#include <array>
#include <atomic>
#include <cmath>

class RedtailsRotaryProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kScopePoints = 128;

    RedtailsRotaryProcessor();
    ~RedtailsRotaryProcessor() override = default;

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
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    // Lock-free telemetry accessors for UI visualizer
    void copyScopeHistory(std::array<float, kScopePoints>& hornOut,
                          std::array<float, kScopePoints>& drumOut,
                          std::array<float, kScopePoints>& beatOut) const noexcept;

    float getCurrentHornHz() const noexcept { return currentHornHz.load(std::memory_order_relaxed); }
    float getCurrentDrumHz() const noexcept { return currentDrumHz.load(std::memory_order_relaxed); }
    bool isBrakeEngaged() const noexcept    { return brakeEngaged.load(std::memory_order_relaxed); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void pushScopePoint(float hornMod, float drumMod, float combinedBeat) noexcept;

    juce::AudioProcessorValueTreeState apvts;

    // Shared DSP primitives
    std::array<redtails::dsp::ClassASaturator, 2> preampTubes;
    std::array<redtails::dsp::OnePoleHP, 2> preampDcBlockers;

    // 2-stage cascaded Linkwitz-Riley-style crossover split (400 Hz - 1.2 kHz)
    std::array<redtails::dsp::OnePoleLP, 2> drumCrossoverLP1;
    std::array<redtails::dsp::OnePoleLP, 2> drumCrossoverLP2;
    std::array<redtails::dsp::OnePoleHP, 2> hornCrossoverHP1;
    std::array<redtails::dsp::OnePoleHP, 2> hornCrossoverHP2;

    // Directional cabinet air-damping filters for the rotating horn
    std::array<redtails::dsp::OnePoleLP, 2> hornAirShadeLP;

    // Stereo Doppler delay lines (2 for horn L/R, 2 for drum L/R)
    std::array<redtails::dsp::ModDelayLine, 2> hornDopplerDelays;
    std::array<redtails::dsp::ModDelayLine, 2> drumDopplerDelays;

    // Independent Quadrature LFOs for horn and drum rotors
    redtails::dsp::QuadratureLFO hornLfo;
    redtails::dsp::QuadratureLFO drumLfo;
    double hornPhaseRad = 0.0;
    double drumPhaseRad = 0.0;

    // Rotor inertia state (Hz)
    double hornCurrentFreqHz = 0.75;
    double drumCurrentFreqHz = 0.65;

    redtails::dsp::MidiCCMapper midiCCMapper;

    // Smoothed parameter values
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothSpeedMorph;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothHornDrum;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothMix;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothBrakeRamp;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothTubeDrive;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothMicSpread;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothCrossoverHz;

    // Cached atomic parameter pointers
    std::atomic<float>* speedParam     = nullptr;
    std::atomic<float>* hornDrumParam  = nullptr;
    std::atomic<float>* mixParam       = nullptr;
    std::atomic<float>* brakeRampParam = nullptr;
    std::atomic<float>* tubeDriveParam = nullptr;
    std::atomic<float>* micSpreadParam = nullptr;
    std::atomic<float>* crossoverParam = nullptr;

    // Lock-free scope ring buffer
    std::array<std::atomic<float>, kScopePoints> hornRing {};
    std::array<std::atomic<float>, kScopePoints> drumRing {};
    std::array<std::atomic<float>, kScopePoints> beatRing {};
    std::atomic<int> ringWriteIndex { 0 };

    std::atomic<float> currentHornHz { 0.75f };
    std::atomic<float> currentDrumHz { 0.65f };
    std::atomic<bool> brakeEngaged   { false };

    int scopeDecimationCounter = 0;
    int scopeDecimationPeriod  = 256;
    double currentSampleRate   = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsRotaryProcessor)
};
