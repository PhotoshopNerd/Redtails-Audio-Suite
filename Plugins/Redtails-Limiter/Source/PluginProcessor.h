#pragma once
#include <JuceHeader.h>
#include <vector>
#include <cstdint>
#include "DSP/MidiCCMapper.h"
#include "DSP/MacroController.h"
#include "DSP/DynamicsCore.h"
#include "UI/SingleSuiteVisualizers.h"

class RedtailsLimiterAudioProcessor : public juce::AudioProcessor {
public:
    static constexpr size_t kNumMacroTargets = 8;

    RedtailsLimiterAudioProcessor();
    ~RedtailsLimiterAudioProcessor() override;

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
    // Zero-allocation O(1) amortized sliding-window maximum filter (monotonic deque)
    class SlidingMaxFilter {
    public:
        void prepare(int maxWindowSamples) {
            int sz = 1;
            while (sz < maxWindowSamples + 4) sz <<= 1;
            valRing.assign(static_cast<size_t>(sz), 0.0f);
            idxRing.assign(static_cast<size_t>(sz), 0);
            mask = sz - 1;
            reset();
        }

        void reset() noexcept {
            head = 0;
            tail = 0;
            sampleIndex = 0;
        }

        inline float process(float x, int windowSamples) noexcept {
            const int win = std::max(1, windowSamples);
            const int64_t curIdx = sampleIndex++;

            while (head != tail) {
                const int back = (tail - 1) & mask;
                if (valRing[static_cast<size_t>(back)] <= x)
                    tail = back;
                else
                    break;
            }

            valRing[static_cast<size_t>(tail)] = x;
            idxRing[static_cast<size_t>(tail)] = curIdx;
            tail = (tail + 1) & mask;

            const int64_t minValidIdx = curIdx - static_cast<int64_t>(win) + 1;
            while (head != tail && idxRing[static_cast<size_t>(head)] < minValidIdx)
                head = (head + 1) & mask;

            return valRing[static_cast<size_t>(head)];
        }

    private:
        std::vector<float> valRing;
        std::vector<int64_t> idxRing;
        int mask = 0;
        int head = 0;
        int tail = 0;
        int64_t sampleIndex = 0;
    };

    // Zero-allocation FIR boxcar moving-average smoother for click-free lookahead attack ramps
    class MovingAverageSmoother {
    public:
        void prepare(int maxWindowSamples) {
            int sz = 1;
            while (sz < maxWindowSamples + 4) sz <<= 1;
            ring.assign(static_cast<size_t>(sz), 0.0f);
            mask = sz - 1;
            maxWin = sz - 2;
            reset();
        }

        void reset() noexcept {
            std::fill(ring.begin(), ring.end(), 0.0f);
            writePos = 0;
            runningSum = 0.0;
            currentWin = 1;
        }

        inline float process(float x, int targetWindowSamples) noexcept {
            const int win = std::clamp(targetWindowSamples, 1, maxWin);
            if (win != currentWin) {
                // Recompute sum cleanly when window length changes to prevent drift
                currentWin = win;
                ring[static_cast<size_t>(writePos)] = x;
                double sum = 0.0;
                for (int k = 0; k < currentWin; ++k) {
                    const int pos = (writePos - k) & mask;
                    sum += static_cast<double>(ring[static_cast<size_t>(pos)]);
                }
                runningSum = sum;
                writePos = (writePos + 1) & mask;
                return static_cast<float>(runningSum / static_cast<double>(currentWin));
            }

            const int oldestPos = (writePos - currentWin) & mask;
            runningSum -= static_cast<double>(ring[static_cast<size_t>(oldestPos)]);
            ring[static_cast<size_t>(writePos)] = x;
            runningSum += static_cast<double>(x);
            writePos = (writePos + 1) & mask;

            if (runningSum < 0.0)
                runningSum = 0.0;
            return static_cast<float>(runningSum / static_cast<double>(currentWin));
        }

    private:
        std::vector<float> ring;
        int mask = 0;
        int maxWin = 1;
        int writePos = 0;
        int currentWin = 1;
        double runningSum = 0.0;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static SingleSuite::MacroController<kNumMacroTargets>::SpecArray createMacroSpecs();

    SingleSuite::MidiCCMapper midiMapper;
    SingleSuite::MacroController<kNumMacroTargets> macroController;

    SingleSuite::TruePeakOversampler4x oversamplerL, oversamplerR;
    SingleSuite::StereoLookaheadDelay lookahead;
    SingleSuite::CrestAutoRelease autoRelease;

    SlidingMaxFilter peakHoldL, peakHoldR;
    MovingAverageSmoother attackFirL, attackFirR;

    SingleSuite::VisualizerFIFO envFIFO;
    SingleSuite::VisualizerFIFO grFIFO;

    juce::SmoothedValue<float> smoothDrive;
    double currentSampleRate = 48000.0;
    int fixedLookaheadSamp = 240;

    float fastRelDbL = 0.0f, slowRelDbL = 0.0f;
    float fastRelDbR = 0.0f, slowRelDbR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedtailsLimiterAudioProcessor)
};
