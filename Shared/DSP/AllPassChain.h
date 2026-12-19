#pragma once
#include <JuceHeader.h>
#include <array>
#include <cmath>
#include <algorithm>

namespace SingleSuite {

// Up to 12 cascaded 1st-order all-pass stages for classic analog phaser sweeps
class AllPassChain {
public:
    static constexpr int kMaxStages = 12;

    void prepare(double sr) noexcept {
        sampleRate = std::max(1.0f, static_cast<float>(sr));
        reset();
    }

    void reset() noexcept {
        z1.fill(0.0f);
    }

    inline float process(float input, float notchFreqHz, int activeStages) noexcept {
        const float f = std::clamp(notchFreqHz, 40.0f, sampleRate * 0.42f);
        const float t = std::tan(juce::MathConstants<float>::pi * f / sampleRate);
        const float a = (t - 1.0f) / (t + 1.0f);

        float x = input;
        const int n = std::clamp(activeStages, 2, kMaxStages);
        for (int i = 0; i < n; ++i) {
            const auto ui = static_cast<size_t>(i);
            const float y = a * x + z1[ui];
            z1[ui] = x - a * y;
            x = y;
        }
        return x;
    }

private:
    float sampleRate = 48000.0f;
    std::array<float, kMaxStages> z1{};
};

} // namespace SingleSuite
