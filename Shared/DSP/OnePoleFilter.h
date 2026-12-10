#pragma once
#include <JuceHeader.h>
#include <cmath>
#include <algorithm>

namespace SingleSuite {

class OnePoleLP {
public:
    void prepare(double sr) noexcept { sampleRate = std::max(1.0f, static_cast<float>(sr)); reset(); }
    void reset() noexcept { z1 = 0.0f; }

    inline void setCutoffHz(float hz) noexcept {
        const float f = std::clamp(hz, 20.0f, sampleRate * 0.45f);
        b = std::exp(-juce::MathConstants<float>::twoPi * f / sampleRate);
        a = 1.0f - b;
    }

    inline float process(float x) noexcept {
        z1 = x * a + z1 * b;
        return z1;
    }

private:
    float sampleRate = 48000.0f;
    float a = 1.0f;
    float b = 0.0f;
    float z1 = 0.0f;
};

class OnePoleHP {
public:
    void prepare(double sr) noexcept { sampleRate = std::max(1.0f, static_cast<float>(sr)); reset(); }
    void reset() noexcept { z1 = 0.0f; }

    inline void setCutoffHz(float hz) noexcept {
        const float f = std::clamp(hz, 10.0f, sampleRate * 0.45f);
        alpha = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * f / sampleRate);
    }

    inline float process(float x) noexcept {
        z1 += alpha * (x - z1);
        return x - z1;
    }

private:
    float sampleRate = 48000.0f;
    float alpha = 0.01f;
    float z1 = 0.0f;
};

} // namespace SingleSuite
