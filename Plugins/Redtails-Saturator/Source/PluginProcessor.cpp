#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

const std::array<juce::String, RedtailsSaturatorProcessor::kNumMacroTargets>&
RedtailsSaturatorProcessor::getTargetParamIDs()
{
    static const std::array<juce::String, kNumMacroTargets> ids {
        "drive_db",
        "even_bias",
        "odd_clip",
        "pre_tilt",
        "low_bump",
        "high_damp",
        "output_db",
        "auto_gain"
    };
    return ids;
}

const std::array<juce::String, RedtailsSaturatorProcessor::kNumMacroTargets>&
RedtailsSaturatorProcessor::getTargetLabels()
{
    static const std::array<juce::String, kNumMacroTargets> labels {
        "DRIVE",
        "EVEN BIAS",
        "ODD CLIP",
        "PRE-TILT",
        "LOW BUMP",
        "HIGH DAMP",
        "OUTPUT",
        "AUTO-GAIN"
    };
    return labels;
}

RedtailsSaturatorProcessor::RedtailsSaturatorProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "RedtailsSaturatorState", createParameterLayout())
{
    macroDriveParam = apvts.getRawParameterValue("macro_drive");
    mixParam        = apvts.getRawParameterValue("mix");

    const auto& ids = getTargetParamIDs();
    for (int i = 0; i < kNumMacroTargets; ++i)
    {
        targetParams[static_cast<size_t>(i)] = apvts.getRawParameterValue(ids[static_cast<size_t>(i)]);
        apvts.addParameterListener(ids[static_cast<size_t>(i)], this);
    }

    apvts.addParameterListener("macro_drive", this);

    configureMacroCurves();
    applyMacroToTargets(macroDriveParam->load());

    // Default MIDI CC bindings (CC 74 -> Saturation Drive, CC 11 -> Dry/Wet Mix)
    midiCCMapper.bindCC(74, "macro_drive");
    midiCCMapper.bindCC(11, "mix");

    visualizer.setBipolarDeltaMode(true);
}

RedtailsSaturatorProcessor::~RedtailsSaturatorProcessor()
{
    apvts.removeParameterListener("macro_drive", this);
    for (const auto& id : getTargetParamIDs())
        apvts.removeParameterListener(id, this);
}

juce::AudioProcessorValueTreeState::ParameterLayout
RedtailsSaturatorProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Primary 2 Knobs
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "macro_drive", 1 },
        "Saturation Drive",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
        0.25f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "mix", 1 },
        "Dry / Wet",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    // 8 Slide-Out Drawer Targets
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "drive_db", 1 },
        "Drive",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.05f),
        6.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "even_bias", 1 },
        "Even Bias",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.005f),
        0.22f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "odd_clip", 1 },
        "Odd Clip",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.005f),
        0.30f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "pre_tilt", 1 },
        "Pre-Tilt",
        juce::NormalisableRange<float>(-6.0f, 6.0f, 0.05f),
        1.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "low_bump", 1 },
        "Low Bump",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.05f),
        1.2f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "high_damp", 1 },
        "High Damp",
        juce::NormalisableRange<float>(2000.0f, 20000.0f, 1.0f, 0.35f),
        16500.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "output_db", 1 },
        "Output",
        juce::NormalisableRange<float>(-18.0f, 12.0f, 0.05f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "auto_gain", 1 },
        "Auto-Gain",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        0.85f));

    return { params.begin(), params.end() };
}

void RedtailsSaturatorProcessor::configureMacroCurves()
{
    // Morphs smoothly from Warm Console (0.0) -> Crushed Tube (1.0)
    macroController.configureTarget(kDriveDb,  0.0f,     24.0f,    1.15f);
    macroController.configureTarget(kEvenBias, 0.12f,    0.88f,    1.25f);
    macroController.configureTarget(kOddClip,  0.20f,    0.92f,    0.90f);
    macroController.configureTarget(kPreTilt,  0.0f,     4.5f,     1.10f);
    macroController.configureTarget(kLowBump,  0.8f,     4.2f,     0.85f);
    macroController.configureTarget(kHighDamp, 19500.0f, 6200.0f,  0.75f);
    macroController.configureTarget(kOutputDb, 0.0f,    -2.5f,     1.00f);
    macroController.configureTarget(kAutoGain, 0.90f,    0.85f,    1.00f);
}

void RedtailsSaturatorProcessor::applyMacroToTargets(float macroNormalized)
{
    isApplyingMacro.store(true, std::memory_order_release);

    const auto& ids = getTargetParamIDs();
    for (int i = 0; i < kNumMacroTargets; ++i)
    {
        const float targetVal = macroController.evaluateTarget(i, macroNormalized);
        if (!macroController.isOverridden(i))
        {
            if (auto* param = apvts.getParameter(ids[static_cast<size_t>(i)]))
            {
                const float norm = param->convertTo0to1(targetVal);
                param->setValueNotifyingHost(norm);
            }
        }
    }

    isApplyingMacro.store(false, std::memory_order_release);
}

void RedtailsSaturatorProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == "macro_drive")
    {
        applyMacroToTargets(newValue);
        return;
    }

    if (isApplyingMacro.load(std::memory_order_acquire))
        return;

    // User moved a drawer control directly: register pick-up override in MacroController
    const auto& ids = getTargetParamIDs();
    for (int i = 0; i < kNumMacroTargets; ++i)
    {
        if (parameterID == ids[static_cast<size_t>(i)])
        {
            macroController.setManualOverride(i, newValue);
            break;
        }
    }
}

bool RedtailsSaturatorProcessor::isTargetOverridden(int index) const noexcept
{
    return macroController.isOverridden(index);
}

void RedtailsSaturatorProcessor::resetAllMacroOverrides()
{
    macroController.clearAllOverrides();
    applyMacroToTargets(macroDriveParam->load());
}

float RedtailsSaturatorProcessor::getMacroComputedValue(int index) const noexcept
{
    return macroController.evaluateTarget(index, macroDriveParam->load());
}

void RedtailsSaturatorProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = std::max(8000.0, sampleRate);
    const double oversampledRate = currentSampleRate * 4.0;

    for (size_t ch = 0; ch < 2; ++ch)
    {
        oversamplers[ch].prepare(currentSampleRate, samplesPerBlock);
        tubeSaturators[ch].prepare(oversampledRate);

        preTiltSplitLP[ch].prepare(currentSampleRate);
        preTiltSplitLP[ch].setCutoff(1000.0f);

        preTiltSplitHP[ch].prepare(currentSampleRate);
        preTiltSplitHP[ch].setCutoff(1000.0f);

        lowBumpLP[ch].prepare(currentSampleRate);
        lowBumpLP[ch].setCutoff(110.0f);

        lowBumpHP[ch].prepare(currentSampleRate);
        lowBumpHP[ch].setCutoff(42.0f);

        // 10 Hz DC blocker at 4x rate to strip DC offset created by asymmetric tube bias
        oversampledDcBlocker[ch].prepare(oversampledRate);
        oversampledDcBlocker[ch].setCutoff(10.0f);

        postHighDampLP[ch].prepare(currentSampleRate);
        postHighDampLP[ch].setCutoff(targetParams[kHighDamp]->load());
    }

    oversamplerLatencySamples = std::max(0, oversamplers[0].getLatencySamples());
    setLatencySamples(oversamplerLatencySamples);

    const size_t delayCap = static_cast<size_t>(oversamplerLatencySamples + 16);
    for (size_t ch = 0; ch < 2; ++ch)
    {
        dryDelayBuffer[ch].assign(delayCap, 0.0f);
        dryDelayWritePos[ch] = 0;
    }

    constexpr double rampSeconds = 0.02;
    smoothDriveDb.reset(currentSampleRate, rampSeconds);
    smoothEvenBias.reset(currentSampleRate, rampSeconds);
    smoothOddClip.reset(currentSampleRate, rampSeconds);
    smoothPreTiltDb.reset(currentSampleRate, rampSeconds);
    smoothLowBumpDb.reset(currentSampleRate, rampSeconds);
    smoothHighDampHz.reset(currentSampleRate, rampSeconds);
    smoothOutputDb.reset(currentSampleRate, rampSeconds);
    smoothAutoGain.reset(currentSampleRate, rampSeconds);
    smoothMix.reset(currentSampleRate, rampSeconds);

    visualizer.prepare(currentSampleRate, samplesPerBlock);
    visualizer.setBipolarDeltaMode(true);
}

void RedtailsSaturatorProcessor::releaseResources()
{
    for (size_t ch = 0; ch < 2; ++ch)
    {
        oversamplers[ch].reset();
        dryDelayBuffer[ch].clear();
    }
}

bool RedtailsSaturatorProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainIn.isDisabled() || mainOut.isDisabled())
        return false;

    return (mainIn == mainOut) && (mainIn == juce::AudioChannelSet::mono()
                                || mainIn == juce::AudioChannelSet::stereo());
}

float RedtailsSaturatorProcessor::processWaveshaper4x(int channel,
                                                      float sample,
                                                      float driveLin,
                                                      float evenBias,
                                                      float oddClip) noexcept
{
    const size_t ch = static_cast<size_t>(channel);
    std::array<float, 4> upSamples {};
    oversamplers[ch].upsample(sample, upSamples.data());

    // Asymmetric tube bias + Class-A triode / odd tape-clip blend at 4x rate
    const float biasOffset = evenBias * 0.34f;
    const float biasNorm   = tubeSaturators[ch].processSample(biasOffset);

    for (int i = 0; i < 4; ++i)
    {
        const float driven = upSamples[static_cast<size_t>(i)] * driveLin;

        // Even-order harmonic path (biased Class-A tube curve minus static bias offset)
        const float evenStage = tubeSaturators[ch].processSample(driven + biasOffset) - biasNorm;

        // Odd-order harmonic path (symmetric tape/transistor saturation)
        const float tapeDrive = 1.0f + oddClip * 2.75f;
        const float oddStage  = std::tanh(evenStage * tapeDrive) / std::tanh(tapeDrive);

        const float shaped = evenStage + oddClip * (oddStage - evenStage);
        upSamples[static_cast<size_t>(i)] = oversampledDcBlocker[ch].processSample(shaped);
    }

    return oversamplers[ch].downsample(upSamples.data());
}

void RedtailsSaturatorProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = std::min(2, buffer.getNumChannels());
    const int numSamples  = buffer.getNumSamples();
    if (numChannels == 0 || numSamples == 0)
        return;

    // Route incoming MIDI CCs to APVTS parameters
    midiCCMapper.processMidiBuffer(midiMessages, apvts);

    // Update target values for sample-accurate smoothing
    smoothDriveDb.setTargetValue(targetParams[kDriveDb]->load());
    smoothEvenBias.setTargetValue(targetParams[kEvenBias]->load());
    smoothOddClip.setTargetValue(targetParams[kOddClip]->load());
    smoothPreTiltDb.setTargetValue(targetParams[kPreTilt]->load());
    smoothLowBumpDb.setTargetValue(targetParams[kLowBump]->load());
    smoothHighDampHz.setTargetValue(targetParams[kHighDamp]->load());
    smoothOutputDb.setTargetValue(targetParams[kOutputDb]->load());
    smoothAutoGain.setTargetValue(targetParams[kAutoGain]->load());
    smoothMix.setTargetValue(mixParam->load() * 0.01f);

    const int delayLen = static_cast<int>(dryDelayBuffer[0].size());

    for (int n = 0; n < numSamples; ++n)
    {
        const float driveDb    = smoothDriveDb.getNextValue();
        const float evenBias   = smoothEvenBias.getNextValue();
        const float oddClip    = smoothOddClip.getNextValue();
        const float preTiltDb  = smoothPreTiltDb.getNextValue();
        const float lowBumpDb  = smoothLowBumpDb.getNextValue();
        const float highDampHz = smoothHighDampHz.getNextValue();
        const float outputDb   = smoothOutputDb.getNextValue();
        const float autoGain   = smoothAutoGain.getNextValue();
        const float mix        = smoothMix.getNextValue();

        const float driveLin     = juce::Decibels::decibelsToGain(driveDb);
        const float tiltHighGain = juce::Decibels::decibelsToGain(preTiltDb * 0.5f);
        const float tiltLowGain  = juce::Decibels::decibelsToGain(-preTiltDb * 0.5f);
        const float bumpGain     = juce::Decibels::decibelsToGain(lowBumpDb) - 1.0f;

        // Compensate perceived loudness rise from drive + bump while preserving harmonic punch
        const float autoCompDb   = -driveDb * 0.58f * autoGain - lowBumpDb * 0.22f * autoGain;
        const float postGainLin  = juce::Decibels::decibelsToGain(outputDb + autoCompDb);

        float frameDryPeak = 0.0f;
        float frameWetPeak = 0.0f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const size_t c = static_cast<size_t>(ch);
            float* channelData = buffer.getWritePointer(ch);
            const float inputSample = channelData[n];

            // Store dry sample in latency-matched circular buffer
            float alignedDry = inputSample;
            if (oversamplerLatencySamples > 0 && delayLen > 0)
            {
                int writeIdx = dryDelayWritePos[c];
                dryDelayBuffer[c][static_cast<size_t>(writeIdx)] = inputSample;

                int readIdx = writeIdx - oversamplerLatencySamples;
                if (readIdx < 0)
                    readIdx += delayLen;

                alignedDry = dryDelayBuffer[c][static_cast<size_t>(readIdx)];
                dryDelayWritePos[c] = (writeIdx + 1) % delayLen;
            }

            // 1. Pre-Tilt EQ + Head-Bump warmth
            const float lowBand  = preTiltSplitLP[c].processSample(inputSample);
            const float highBand = preTiltSplitHP[c].processSample(inputSample);
            float preShaped = lowBand * tiltLowGain + highBand * tiltHighGain;

            const float headBumpBand = lowBumpHP[c].processSample(lowBumpLP[c].processSample(preShaped));
            preShaped += headBumpBand * bumpGain;

            // 2. 4x Oversampled Tube/Tape Saturation
            float wet = processWaveshaper4x(ch, preShaped, driveLin, evenBias, oddClip);

            // 3. Post High-Damp 1-Pole Rolloff + Auto-Gain & Output Trim
            postHighDampLP[c].setCutoff(highDampHz);
            wet = postHighDampLP[c].processSample(wet) * postGainLin;

            // 4. Phase-aligned Wet/Dry Blend
            const float outSample = alignedDry + mix * (wet - alignedDry);
            channelData[n] = outSample;

            frameDryPeak = std::max(frameDryPeak, std::abs(alignedDry));
            frameWetPeak = std::max(frameWetPeak, std::abs(outSample));
        }

        // Push bipolar delta dB (+dB harmonic boost / -dB peak compression) to visualizer
        if (frameDryPeak > 1.0e-5f || frameWetPeak > 1.0e-5f)
        {
            const float dryDb = juce::Decibels::gainToDecibels(std::max(frameDryPeak, 1.0e-5f));
            const float wetDb = juce::Decibels::gainToDecibels(std::max(frameWetPeak, 1.0e-5f));
            const float deltaDb = std::clamp(wetDb - dryDb, -18.0f, 18.0f);
            visualizer.pushDeltaSample(deltaDb);
        }
        else
        {
            visualizer.pushDeltaSample(0.0f);
        }
    }
}

void RedtailsSaturatorProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsSaturatorProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RedtailsSaturatorProcessor();
}
