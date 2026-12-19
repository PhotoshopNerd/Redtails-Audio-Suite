#pragma once
#include <JuceHeader.h>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include "OnePoleFilter.h"

namespace SingleSuite {

inline float dbToGain(float db) noexcept {
    return std::pow(10.0f, db * 0.05f);
}

inline float gainToDb(float g) noexcept {
    return 20.0f * std::log10(std::max(g, 1.0e-7f));
}

// 2nd-order Butterworth biquad for clean sidechain detector filtering
class SidechainBiquad {
public:
    void reset() noexcept { z1 = 0.0f; z2 = 0.0f; }

    void setHighPass(double sampleRate, float freqHz) noexcept {
        const float sr = std::max(1.0f, static_cast<float>(sampleRate));
        const float f  = std::clamp(freqHz, 15.0f, sr * 0.42f);
        const float w0 = juce::MathConstants<float>::twoPi * f / sr;
        const float cosW = std::cos(w0);
        const float sinW = std::sin(w0);
        const float alpha = sinW * 0.70710678f; // Q = 1/sqrt(2) Butterworth

        const float a0Inv = 1.0f / (1.0f + alpha);
        b0 =  (1.0f + cosW) * 0.5f * a0Inv;
        b1 = -(1.0f + cosW) * a0Inv;
        b2 =  (1.0f + cosW) * 0.5f * a0Inv;
        a1 = -2.0f * cosW * a0Inv;
        a2 =  (1.0f - alpha) * a0Inv;
    }

    void setLowPass(double sampleRate, float freqHz) noexcept {
        const float sr = std::max(1.0f, static_cast<float>(sampleRate));
        const float f  = std::clamp(freqHz, 80.0f, sr * 0.45f);
        const float w0 = juce::MathConstants<float>::twoPi * f / sr;
        const float cosW = std::cos(w0);
        const float sinW = std::sin(w0);
        const float alpha = sinW * 0.70710678f;

        const float a0Inv = 1.0f / (1.0f + alpha);
        b0 = (1.0f - cosW) * 0.5f * a0Inv;
        b1 = (1.0f - cosW) * a0Inv;
        b2 = (1.0f - cosW) * 0.5f * a0Inv;
        a1 = -2.0f * cosW * a0Inv;
        a2 = (1.0f - alpha) * a0Inv;
    }

    inline float process(float x) noexcept {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;
};

// Sample-accurate stereo lookahead delay buffer
class StereoLookaheadDelay {
public:
    void prepare(int maxSamples) {
        int sz = 1;
        while (sz < maxSamples + 16) sz <<= 1;
        bufL.assign(static_cast<size_t>(sz), 0.0f);
        bufR.assign(static_cast<size_t>(sz), 0.0f);
        mask = sz - 1;
        maxDelay = sz - 2;
        writePos = 0;
        delaySamples = 0;
    }

    void reset() {
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        writePos = 0;
    }

    void setDelaySamples(int samples) noexcept {
        delaySamples = std::clamp(samples, 0, maxDelay);
    }

    int getDelaySamples() const noexcept { return delaySamples; }

    inline void process(float inL, float inR, float& outL, float& outR) noexcept {
        if (delaySamples <= 0 || mask <= 0) {
            outL = inL;
            outR = inR;
            return;
        }
        bufL[static_cast<size_t>(writePos)] = inL;
        bufR[static_cast<size_t>(writePos)] = inR;

        const int readPos = (writePos - delaySamples) & mask;
        outL = bufL[static_cast<size_t>(readPos)];
        outR = bufR[static_cast<size_t>(readPos)];

        writePos = (writePos + 1) & mask;
    }

private:
    std::vector<float> bufL, bufR;
    int mask = 0;
    int maxDelay = 0;
    int writePos = 0;
    int delaySamples = 0;
};

// Exponential attack/release envelope ballistics
class BallisticsEnvelope {
public:
    void prepare(double sr) noexcept {
        sampleRate = std::max(1.0f, static_cast<float>(sr));
        reset(0.0f);
    }

    void reset(float initialVal = 0.0f) noexcept {
        env = initialVal;
    }

    void setTimesMs(float attackMs, float releaseMs) noexcept {
        const float atkSec = std::max(0.00002f, attackMs * 0.001f);
        const float relSec = std::max(0.0005f, releaseMs * 0.001f);
        atkCoeff = std::exp(-1.0f / (atkSec * sampleRate));
        relCoeff = std::exp(-1.0f / (relSec * sampleRate));
    }

    inline float process(float target) noexcept {
        const float c = (target > env) ? atkCoeff : relCoeff;
        env = target + c * (env - target);
        return env;
    }

    float getCurrent() const noexcept { return env; }

private:
    float sampleRate = 48000.0f;
    float atkCoeff = 0.0f;
    float relCoeff = 0.0f;
    float env = 0.0f;
};

// Crest-factor dual-stage program-dependent auto-release modulator
class CrestAutoRelease {
public:
    void prepare(double sr) noexcept {
        fastPeak.prepare(sr);
        slowRms.prepare(sr);
        fastPeak.setTimesMs(0.2f, 18.0f);
        slowRms.setTimesMs(35.0f, 260.0f);
        reset();
    }

    void reset() noexcept {
        fastPeak.reset(0.0f);
        slowRms.reset(0.0f);
    }

    // Returns effective release in ms modulated by signal crest factor
    inline float computeEffectiveReleaseMs(float rectLevel, float baseReleaseMs, float autoBlend) noexcept {
        const float p = fastPeak.process(rectLevel);
        const float r = slowRms.process(rectLevel);
        const float crestDb = std::clamp(gainToDb(p + 1.0e-6f) - gainToDb(r + 1.0e-6f), 0.0f, 20.0f);
        const float crestNorm = crestDb / 20.0f; // 1.0 = spiky transient, 0.0 = sustained note

        // Transient peaks get fast recovery (0.28x base), sustained notes keep smooth full release
        const float autoRelMs = std::max(14.0f, baseReleaseMs * (1.0f - 0.72f * crestNorm));
        return baseReleaseMs + autoBlend * (autoRelMs - baseReleaseMs);
    }

private:
    BallisticsEnvelope fastPeak;
    BallisticsEnvelope slowRms;
};

// C1-continuous soft-knee gain computers in dB
namespace TransferCurves {

inline float compressorGainDb(float inDb, float threshDb, float ratio, float kneeDb) noexcept {
    const float r = std::max(1.0f, ratio);
    const float slope = (1.0f / r) - 1.0f;
    const float halfKnee = std::max(0.0f, kneeDb * 0.5f);

    if (halfKnee > 0.01f && std::abs(inDb - threshDb) < halfKnee) {
        const float diff = inDb - threshDb + halfKnee;
        return slope * (diff * diff) / (4.0f * halfKnee);
    }
    if (inDb > threshDb) {
        return slope * (inDb - threshDb);
    }
    return 0.0f;
}

inline float expanderGainDb(float inDb, float threshDb, float ratio, float kneeDb, float maxRangeDb) noexcept {
    const float r = std::max(1.0f, ratio);
    const float slope = r - 1.0f;
    const float halfKnee = std::max(0.0f, kneeDb * 0.5f);
    const float floorDb = std::min(0.0f, maxRangeDb);

    float attenDb = 0.0f;
    if (halfKnee > 0.01f && std::abs(inDb - threshDb) < halfKnee) {
        const float diff = threshDb + halfKnee - inDb;
        attenDb = -slope * (diff * diff) / (4.0f * halfKnee);
    } else if (inDb < threshDb) {
        attenDb = -slope * (threshDb - inDb);
    }
    return std::max(attenDb, floorDb);
}

} // namespace TransferCurves

// Warm Class-A harmonic saturator with DC blocker
class ClassASaturator {
public:
    void prepare(double sr) noexcept {
        dcBlockL.prepare(sr);
        dcBlockR.prepare(sr);
        dcBlockL.setCutoffHz(10.0f);
        dcBlockR.setCutoffHz(10.0f);
    }

    void reset() noexcept {
        dcBlockL.reset();
        dcBlockR.reset();
    }

    inline void processStereo(float& l, float& r, float drive01) noexcept {
        const float d = std::clamp(drive01, 0.0f, 1.0f);
        if (d <= 0.001f)
            return;

        const float preGain = 1.0f + d * 2.2f;
        const float norm = 1.0f / std::tanh(preGain);
        const float asym = 0.08f * d;

        auto shape = [&](float x) noexcept {
            const float driven = x * preGain + asym * (x * x);
            return std::tanh(driven) * norm;
        };

        const float wetL = dcBlockL.process(shape(l));
        const float wetR = dcBlockR.process(shape(r));

        l += d * (wetL - l);
        r += d * (wetR - r);
    }

private:
    OnePoleHP dcBlockL, dcBlockR;
};

// Polyphase IIR Halfband 2x Resampler (HIIR 4th-order elliptic coefficients)
class PolyphaseHalfband2x {
public:
    void reset() noexcept {
        a0_x1 = a0_y1 = a1_x1 = a1_y1 = 0.0f;
        b0_x1 = b0_y1 = b1_x1 = b1_y1 = 0.0f;
    }

    inline void upsample(float x, float& outEven, float& outOdd) noexcept {
        outEven = processBranchA(x);
        outOdd  = processBranchB(x);
    }

    inline float downsample(float inEven, float inOdd) noexcept {
        return 0.5f * (processBranchA(inEven) + processBranchB(inOdd));
    }

private:
    // Stable 1st-order allpass section: H(z) = (c + z^-1) / (1 + c * z^-1)
    static inline float allpass1(float x, float c, float& x1, float& y1) noexcept {
        const float y = c * (x - y1) + x1;
        x1 = x;
        y1 = y;
        return y;
    }

    inline float processBranchA(float x) noexcept {
        constexpr float c0 = 0.0798664262f;
        constexpr float c1 = 0.5453536511f;
        return allpass1(allpass1(x, c0, a0_x1, a0_y1), c1, a1_x1, a1_y1);
    }

    inline float processBranchB(float x) noexcept {
        constexpr float c0 = 0.2838293449f;
        constexpr float c1 = 0.8344118915f;
        return allpass1(allpass1(x, c0, b0_x1, b0_y1), c1, b1_x1, b1_y1);
    }

    float a0_x1 = 0.0f, a0_y1 = 0.0f, a1_x1 = 0.0f, a1_y1 = 0.0f;
    float b0_x1 = 0.0f, b0_y1 = 0.0f, b1_x1 = 0.0f, b1_y1 = 0.0f;
};

// 4x True-Peak Oversampler for inter-sample peak detection & alias-free clipping
class TruePeakOversampler4x {
public:
    void reset() noexcept {
        up1.reset();
        up2.reset();
        dn1.reset();
        dn2.reset();
    }

    inline void upsample4x(float x, float out4[4]) noexcept {
        float e = 0.0f, o = 0.0f;
        up1.upsample(x, e, o);
        up2.upsample(e, out4[0], out4[1]);
        up2.upsample(o, out4[2], out4[3]);
    }

    inline float downsample4x(const float in4[4]) noexcept {
        const float e = dn1.downsample(in4[0], in4[1]);
        const float o = dn1.downsample(in4[2], in4[3]);
        return dn2.downsample(e, o);
    }

private:
    PolyphaseHalfband2x up1, up2;
    PolyphaseHalfband2x dn1, dn2;
};

} // namespace SingleSuite
