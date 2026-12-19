#pragma once
#include <JuceHeader.h>
#include <vector>
#include <cmath>
#include <algorithm>

namespace SingleSuite {

// Modulated Delay Line with 4-Point, 3rd-Order Hermite (Catmull-Rom) Interpolation
class ModDelayLine {
public:
    void prepare(int maxSamples) {
        int sz = 1;
        while (sz < maxSamples + 64) sz <<= 1;
        buffer.assign(static_cast<size_t>(sz), 0.0f);
        bufSizeF = static_cast<float>(sz);
        mask = sz - 1;
        maxDelayF = static_cast<float>(sz - 4);
        writePos = 0;
    }

    void reset() {
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    inline void push(float x) noexcept {
        if (buffer.empty()) return;
        buffer[static_cast<size_t>(writePos)] = x;
        writePos = (writePos + 1) & mask;
    }

    inline float read(float delaySamples) const noexcept {
        if (buffer.empty()) return 0.0f;
        const float d = std::clamp(delaySamples, 2.0f, maxDelayF);
        float readPos = static_cast<float>(writePos) - d;
        if (readPos < 0.0f) readPos += bufSizeF;

        const int i1 = static_cast<int>(readPos) & mask;
        const float frac = readPos - static_cast<float>(static_cast<int>(readPos));

        const int i0 = (i1 - 1) & mask;
        const int i2 = (i1 + 1) & mask;
        const int i3 = (i1 + 2) & mask;

        const float y0 = buffer[static_cast<size_t>(i0)];
        const float y1 = buffer[static_cast<size_t>(i1)];
        const float y2 = buffer[static_cast<size_t>(i2)];
        const float y3 = buffer[static_cast<size_t>(i3)];

        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

private:
    std::vector<float> buffer;
    float bufSizeF = 1.0f;
    float maxDelayF = 1.0f;
    int mask = 0;
    int writePos = 0;
};

// Dual-tap equal-power crossfading delay reader.
// Eliminates Doppler pitch-bending when sweeping Delay Time / Space knobs.
class PitchFreeDelayTap {
public:
    void prepare(double sampleRate, float fadeMs = 35.0f) noexcept {
        fadeSamples = std::max(16.0f, static_cast<float>(sampleRate) * fadeMs * 0.001f);
        fadeInc = 1.0f / fadeSamples;
    }

    void reset(float initialDelaySamples) noexcept {
        delayA = initialDelaySamples;
        delayB = initialDelaySamples;
        pendingDelay = initialDelaySamples;
        fadePos = 0.0f;
        fading = false;
    }

    inline void setTarget(float targetDelaySamples) noexcept {
        pendingDelay = targetDelaySamples;
        if (!fading && std::abs(pendingDelay - delayA) > 0.5f) {
            delayB = pendingDelay;
            fadePos = 0.0f;
            fading = true;
        }
    }

    inline float read(const ModDelayLine& line, float modOffsetSamples = 0.0f) noexcept {
        if (!fading) {
            return line.read(delayA + modOffsetSamples);
        }

        const float sA = line.read(delayA + modOffsetSamples);
        const float sB = line.read(delayB + modOffsetSamples);
        const float angle = fadePos * juce::MathConstants<float>::halfPi;
        const float out = sA * std::cos(angle) + sB * std::sin(angle);

        fadePos += fadeInc;
        if (fadePos >= 1.0f) {
            delayA = delayB;
            if (std::abs(pendingDelay - delayA) > 0.5f) {
                delayB = pendingDelay;
                fadePos = 0.0f;
            } else {
                fadePos = 0.0f;
                fading = false;
            }
        }
        return out;
    }

private:
    float fadeSamples = 1680.0f;
    float fadeInc = 1.0f / 1680.0f;
    float delayA = 480.0f;
    float delayB = 480.0f;
    float pendingDelay = 480.0f;
    float fadePos = 0.0f;
    bool fading = false;
};

} // namespace SingleSuite
