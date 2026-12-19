#pragma once
#include <JuceHeader.h>
#include <cmath>
#include <algorithm>

namespace SingleSuite {

enum class LFOWaveform {
    Sine = 0,
    Triangle = 1,
    Square = 2,
    RampUp = 3
};

class QuadratureLFO {
public:
    void prepare(double sr) noexcept {
        sampleRate = std::max(1.0f, static_cast<float>(sr));
        phase = 0.0f;
    }

    void reset() noexcept { phase = 0.0f; }

    inline void setRateHz(float hz) noexcept {
        phaseInc = std::clamp(hz, 0.01f, 30.0f) / sampleRate;
    }

    // Returns unipolar [0..1] L/R modulation values with configurable stereo phase offset (0..0.5 cycles)
    inline void nextStereo(LFOWaveform shape, float stereoPhaseOffsetCycles, float& outL, float& outR) noexcept {
        const float pL = phase;
        float pR = phase + stereoPhaseOffsetCycles;
        pR -= std::floor(pR);

        outL = evaluate(shape, pL);
        outR = evaluate(shape, pR);

        phase += phaseInc;
        phase -= std::floor(phase);
    }

    // Returns bipolar [-1..1] sine at current phase + offset (in cycles) without advancing
    inline float sampleSineAtOffset(float phaseOffsetCycles) const noexcept {
        float p = phase + phaseOffsetCycles;
        p -= std::floor(p);
        return std::sin(p * juce::MathConstants<float>::twoPi);
    }

    inline void advance() noexcept {
        phase += phaseInc;
        phase -= std::floor(phase);
    }

private:
    static inline float evaluate(LFOWaveform shape, float p) noexcept {
        switch (shape) {
            case LFOWaveform::Sine:
                return 0.5f + 0.5f * std::sin(p * juce::MathConstants<float>::twoPi);
            case LFOWaveform::Triangle:
                return (p < 0.5f) ? (p * 2.0f) : (2.0f - p * 2.0f);
            case LFOWaveform::Square: {
                const float s = std::sin(p * juce::MathConstants<float>::twoPi);
                return 0.5f + 0.5f * std::tanh(s * 6.0f);
            }
            case LFOWaveform::RampUp:
                return p;
            default:
                return 0.5f + 0.5f * std::sin(p * juce::MathConstants<float>::twoPi);
        }
    }

    float sampleRate = 48000.0f;
    float phase = 0.0f;
    float phaseInc = 0.0001f;
};

} // namespace SingleSuite
