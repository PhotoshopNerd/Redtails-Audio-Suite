#pragma once
#include <JuceHeader.h>
#include <algorithm>
#include <cmath>
#include "../ModDelayLine.h"
#include "../OnePoleFilter.h"
#include "../QuadratureLFO.h"

namespace SingleSuite::FX {

class ChorusEngine {
public:
    struct Parameters {
        float depth = 0.55f;       // 0.0 - 1.0
        float rateHz = 0.75f;      // 0.05 - 5.0 Hz
        float mix = 0.50f;         // 0.0 - 1.0
        bool fourVoices = true;    // false = 2 voices, true = 4 voices
        float spread = 0.85f;      // 0.0 - 1.0 stereo M/S width
        float highPassHz = 80.0f;  // 20 - 600 Hz
        float toneHz = 12000.0f;   // 1500 - 18000 Hz
        bool sustainBoost = false;
    };

    struct Telemetry {
        float blockPeak = 0.0f;
        float lastMod = 0.5f;
    };

    void prepare(double sampleRate) {
        currentSampleRate = sampleRate;
        lfo.prepare(sampleRate);
        delayL.prepare(static_cast<int>(sampleRate * 0.06));
        delayR.prepare(static_cast<int>(sampleRate * 0.06));
        hpL.prepare(sampleRate);
        hpR.prepare(sampleRate);
        lpL.prepare(sampleRate);
        lpR.prepare(sampleRate);
        hpL.setCutoffHz(params.highPassHz);
        hpR.setCutoffHz(params.highPassHz);
        lpL.setCutoffHz(params.toneHz);
        lpR.setCutoffHz(params.toneHz);

        smoothDepth.reset(sampleRate, 0.025);
        smoothRate.reset(sampleRate, 0.025);
        smoothMix.reset(sampleRate, 0.020);
        smoothSpread.reset(sampleRate, 0.025);
        smoothVoiceBlend.reset(sampleRate, 0.020);

        smoothDepth.setCurrentAndTargetValue(params.depth);
        smoothRate.setCurrentAndTargetValue(params.rateHz);
        smoothMix.setCurrentAndTargetValue(params.mix);
        smoothSpread.setCurrentAndTargetValue(params.spread);
        smoothVoiceBlend.setCurrentAndTargetValue(params.fourVoices ? 1.0f : 0.0f);
    }

    void reset() {
        lfo.reset();
        delayL.reset();
        delayR.reset();
        hpL.reset();
        hpR.reset();
        lpL.reset();
        lpR.reset();
    }

    void setParameters(const Parameters& newParams) {
        params = newParams;
        const float targetDepth = params.sustainBoost
            ? std::min(1.0f, params.depth * 1.35f + 0.15f)
            : params.depth;

        smoothDepth.setTargetValue(targetDepth);
        smoothRate.setTargetValue(params.rateHz);
        smoothMix.setTargetValue(params.mix);
        smoothSpread.setTargetValue(params.spread);
        smoothVoiceBlend.setTargetValue(params.fourVoices ? 1.0f : 0.0f);

        hpL.setCutoffHz(params.highPassHz);
        hpR.setCutoffHz(params.highPassHz);
        lpL.setCutoffHz(params.toneHz);
        lpR.setCutoffHz(params.toneHz);
    }

    Telemetry process(juce::AudioBuffer<float>& buffer, int numInputChannels = 2) {
        Telemetry out;
        const int numSamples = buffer.getNumSamples();
        if (buffer.getNumChannels() < 2 || numSamples == 0)
            return out;

        const float srF = static_cast<float>(currentSampleRate);
        constexpr float baseMs[4] = { 11.2f, 15.7f, 19.3f, 23.8f };
        const float sweepSamp = 0.0045f * srF;

        float* chL = buffer.getWritePointer(0);
        float* chR = buffer.getWritePointer(1);

        for (int i = 0; i < numSamples; ++i) {
            const float dryL = chL[i];
            const float dryR = (numInputChannels > 1) ? chR[i] : dryL;

            lfo.setRateHz(smoothRate.getNextValue());
            const float depth = smoothDepth.getNextValue();
            const float spread = smoothSpread.getNextValue();
            const float mix = smoothMix.getNextValue();
            const float voiceBlend = smoothVoiceBlend.getNextValue();

            delayL.push(dryL);
            delayR.push(dryR);

            const float s0 = lfo.sampleSineAtOffset(0.00f);
            const float s1 = lfo.sampleSineAtOffset(0.50f);
            const float s2 = lfo.sampleSineAtOffset(0.25f);
            const float s3 = lfo.sampleSineAtOffset(0.75f);
            lfo.advance();

            out.lastMod = 0.5f + 0.45f * s0 * depth;

            const float v0 = delayL.read(baseMs[0] * 0.001f * srF + s0 * depth * sweepSamp);
            const float v1 = delayR.read(baseMs[1] * 0.001f * srF + s1 * depth * sweepSamp);

            float wetL = v0;
            float wetR = v1;

            if (voiceBlend > 0.0001f) {
                const float v2 = delayL.read(baseMs[2] * 0.001f * srF + s2 * depth * sweepSamp);
                const float v3 = delayR.read(baseMs[3] * 0.001f * srF + s3 * depth * sweepSamp);
                const float fourL = 0.5f * (v0 + v2);
                const float fourR = 0.5f * (v1 + v3);
                wetL = v0 + voiceBlend * (fourL - v0);
                wetR = v1 + voiceBlend * (fourR - v1);
            }

            const float mid  = 0.5f * (wetL + wetR);
            const float side = 0.5f * (wetL - wetR) * spread;
            wetL = lpL.process(hpL.process(mid + side));
            wetR = lpR.process(hpR.process(mid - side));

            chL[i] = dryL + (wetL - dryL) * mix;
            chR[i] = dryR + (wetR - dryR) * mix;

            out.blockPeak = std::max(out.blockPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
        }

        return out;
    }

private:
    double currentSampleRate = 48000.0;
    Parameters params;

    SingleSuite::QuadratureLFO lfo;
    SingleSuite::ModDelayLine delayL, delayR;
    SingleSuite::OnePoleHP hpL, hpR;
    SingleSuite::OnePoleLP lpL, lpR;

    juce::SmoothedValue<float> smoothDepth, smoothRate, smoothMix, smoothSpread, smoothVoiceBlend;
};

} // namespace SingleSuite::FX
