#pragma once
#include <JuceHeader.h>
#include <algorithm>
#include <cmath>
#include "../AllPassChain.h"
#include "../QuadratureLFO.h"

namespace SingleSuite::FX {

class PhaserEngine {
public:
    struct Parameters {
        float sweep = 0.70f;         // 0.0 - 1.0
        float feedback = 0.45f;      // 0.0 - 0.88
        float mix = 0.50f;           // 0.0 - 1.0
        int numStages = 6;           // 4, 6, or 8
        float rateHz = 0.45f;        // 0.05 - 6.0 Hz
        float centerFreqHz = 750.0f; // 150 - 3500 Hz
        bool sustainBoost = false;
    };

    struct Telemetry {
        float blockPeak = 0.0f;
        float lastMod = 0.5f;
    };

    void prepare(double sampleRate) {
        lfo.prepare(sampleRate);
        apL.prepare(sampleRate);
        apR.prepare(sampleRate);
        fbL = fbR = 0.0f;

        smoothSweep.reset(sampleRate, 0.025);
        smoothFeedback.reset(sampleRate, 0.025);
        smoothMix.reset(sampleRate, 0.020);
        smoothRate.reset(sampleRate, 0.025);
        smoothCenter.reset(sampleRate, 0.030);

        smoothSweep.setCurrentAndTargetValue(params.sweep);
        smoothFeedback.setCurrentAndTargetValue(params.feedback);
        smoothMix.setCurrentAndTargetValue(params.mix);
        smoothRate.setCurrentAndTargetValue(params.rateHz);
        smoothCenter.setCurrentAndTargetValue(params.centerFreqHz);
    }

    void reset() {
        lfo.reset();
        apL.reset();
        apR.reset();
        fbL = fbR = 0.0f;
    }

    void setParameters(const Parameters& newParams) {
        params = newParams;
        const float targetFb = params.sustainBoost
            ? std::min(0.90f, params.feedback + 0.28f)
            : params.feedback;

        smoothSweep.setTargetValue(params.sweep);
        smoothFeedback.setTargetValue(targetFb);
        smoothMix.setTargetValue(params.mix);
        smoothRate.setTargetValue(params.rateHz);
        smoothCenter.setTargetValue(params.centerFreqHz);
    }

    Telemetry process(juce::AudioBuffer<float>& buffer, int numInputChannels = 2) {
        Telemetry out;
        const int numSamples = buffer.getNumSamples();
        if (buffer.getNumChannels() < 2 || numSamples == 0)
            return out;

        const int stages = std::clamp(params.numStages, 2, 12);

        float* chL = buffer.getWritePointer(0);
        float* chR = buffer.getWritePointer(1);

        for (int i = 0; i < numSamples; ++i) {
            const float dryL = chL[i];
            const float dryR = (numInputChannels > 1) ? chR[i] : dryL;

            lfo.setRateHz(smoothRate.getNextValue());
            const float sweep = smoothSweep.getNextValue();
            const float fb = smoothFeedback.getNextValue();
            const float center = smoothCenter.getNextValue();
            const float mix = smoothMix.getNextValue();

            float modL = 0.5f, modR = 0.5f;
            lfo.nextStereo(SingleSuite::LFOWaveform::Sine, 0.25f, modL, modR);
            out.lastMod = 0.5f + (modL - 0.5f) * sweep;

            const float freqL = center * std::pow(2.0f, (modL - 0.5f) * 4.4f * sweep);
            const float freqR = center * std::pow(2.0f, (modR - 0.5f) * 4.4f * sweep);

            const float wetL = apL.process(std::tanh(dryL + fbL * fb), freqL, stages);
            const float wetR = apR.process(std::tanh(dryR + fbR * fb), freqR, stages);
            fbL = wetL;
            fbR = wetR;

            chL[i] = dryL + (wetL - dryL) * mix;
            chR[i] = dryR + (wetR - dryR) * mix;

            out.blockPeak = std::max(out.blockPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
        }

        return out;
    }

private:
    Parameters params;
    SingleSuite::QuadratureLFO lfo;
    SingleSuite::AllPassChain apL, apR;

    juce::SmoothedValue<float> smoothSweep;
    juce::SmoothedValue<float> smoothFeedback;
    juce::SmoothedValue<float> smoothMix;
    juce::SmoothedValue<float> smoothRate;
    juce::SmoothedValue<float> smoothCenter;

    float fbL = 0.0f, fbR = 0.0f;
};

} // namespace SingleSuite::FX
