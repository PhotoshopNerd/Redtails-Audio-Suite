#pragma once
#include <JuceHeader.h>
#include <algorithm>
#include <cmath>
#include "../ModDelayLine.h"
#include "../OnePoleFilter.h"

namespace SingleSuite::FX {

class DelayEngine {
public:
    struct Parameters {
        float timeMs = 350.0f;       // 20 - 1200 ms
        float feedback = 0.45f;      // 0.0 - 0.92
        float mix = 0.35f;           // 0.0 - 1.0
        bool pingPong = false;
        float lowCutHz = 100.0f;     // 20 - 1000 Hz
        float highCutHz = 9000.0f;   // 1000 - 18000 Hz
        bool sustainHold = false;
    };

    struct Telemetry {
        float blockPeak = 0.0f;
        float activeFeedback = 0.45f;
    };

    void prepare(double sampleRate) {
        currentSampleRate = sampleRate;
        delayL.prepare(static_cast<int>(sampleRate * 1.5));
        delayR.prepare(static_cast<int>(sampleRate * 1.5));

        const float initSamp = params.timeMs * 0.001f * static_cast<float>(sampleRate);
        tapL.prepare(sampleRate, 35.0f);
        tapR.prepare(sampleRate, 35.0f);
        tapL.reset(initSamp);
        tapR.reset(initSamp);

        hpL.prepare(sampleRate);
        hpR.prepare(sampleRate);
        lpL.prepare(sampleRate);
        lpR.prepare(sampleRate);
        hpL.setCutoffHz(params.lowCutHz);
        hpR.setCutoffHz(params.lowCutHz);
        lpL.setCutoffHz(params.highCutHz);
        lpR.setCutoffHz(params.highCutHz);

        smoothFeedback.reset(sampleRate, 0.025);
        smoothMix.reset(sampleRate, 0.020);
        smoothFeedback.setCurrentAndTargetValue(params.feedback);
        smoothMix.setCurrentAndTargetValue(params.mix);
    }

    void reset() {
        delayL.reset();
        delayR.reset();
        const float initSamp = params.timeMs * 0.001f * static_cast<float>(currentSampleRate);
        tapL.reset(initSamp);
        tapR.reset(initSamp);
        hpL.reset();
        hpR.reset();
        lpL.reset();
        lpR.reset();
    }

    void setParameters(const Parameters& newParams) {
        params = newParams;
        const float targetFb = params.sustainHold ? 0.96f : params.feedback;
        const float delaySamp = params.timeMs * 0.001f * static_cast<float>(currentSampleRate);

        tapL.setTarget(delaySamp);
        tapR.setTarget(delaySamp);

        smoothFeedback.setTargetValue(targetFb);
        smoothMix.setTargetValue(params.mix);

        hpL.setCutoffHz(params.lowCutHz);
        hpR.setCutoffHz(params.lowCutHz);
        lpL.setCutoffHz(params.highCutHz);
        lpR.setCutoffHz(params.highCutHz);
    }

    Telemetry process(juce::AudioBuffer<float>& buffer, int numInputChannels = 2) {
        Telemetry out;
        out.activeFeedback = params.sustainHold ? 0.96f : params.feedback;

        const int numSamples = buffer.getNumSamples();
        if (buffer.getNumChannels() < 2 || numSamples == 0)
            return out;

        float* chL = buffer.getWritePointer(0);
        float* chR = buffer.getWritePointer(1);

        for (int i = 0; i < numSamples; ++i) {
            const float dryL = chL[i];
            const float dryR = (numInputChannels > 1) ? chR[i] : dryL;

            const float fb  = smoothFeedback.getNextValue();
            const float mix = smoothMix.getNextValue();

            const float readL = lpL.process(hpL.process(tapL.read(delayL)));
            const float readR = lpR.process(hpR.process(tapR.read(delayR)));

            if (params.pingPong) {
                const float monoIn = 0.5f * (dryL + dryR);
                delayL.push(std::tanh(monoIn + readR * fb));
                delayR.push(std::tanh(readL * fb));
            } else {
                delayL.push(std::tanh(dryL + readL * fb));
                delayR.push(std::tanh(dryR + readR * fb));
            }

            const float dryGain = std::cos(mix * juce::MathConstants<float>::halfPi);
            const float wetGain = std::sin(mix * juce::MathConstants<float>::halfPi);

            chL[i] = dryL * dryGain + readL * wetGain;
            chR[i] = dryR * dryGain + readR * wetGain;

            out.blockPeak = std::max(out.blockPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
        }

        return out;
    }

private:
    double currentSampleRate = 48000.0;
    Parameters params;

    SingleSuite::ModDelayLine delayL, delayR;
    SingleSuite::PitchFreeDelayTap tapL, tapR;
    SingleSuite::OnePoleHP hpL, hpR;
    SingleSuite::OnePoleLP lpL, lpR;

    juce::SmoothedValue<float> smoothFeedback, smoothMix;
};

} // namespace SingleSuite::FX
