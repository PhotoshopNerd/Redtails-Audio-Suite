#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

const std::array<juce::String, RedtailsDeEsserProcessor::kNumMacroTargets>&
RedtailsDeEsserProcessor::getTargetParamIDs()
{
    static const std::array<juce::String, kNumMacroTargets> ids {
        "center_freq",
        "bandwidth_q",
        "threshold_db",
        "ratio",
        "attack_ms",
        "release_ms",
        "lookahead_ms",
        "max_range_db"
    };
    return ids;
}

const std::array<juce::String, RedtailsDeEsserProcessor::kNumMacroTargets>&
RedtailsDeEsserProcessor::getTargetLabels()
{
    static const std::array<juce::String, kNumMacroTargets> labels {
        "CENTER FREQ",
        "BANDWIDTH Q",
        "THRESHOLD",
        "RATIO",
        "ATTACK",
        "RELEASE",
        "LOOKAHEAD",
        "MAX RANGE"
    };
    return labels;
}

RedtailsDeEsserProcessor::RedtailsDeEsserProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "RedtailsDeEsserState", createParameterLayout())
{
    macroSibilanceParam = apvts.getRawParameterValue("macro_sibilance");
    mixParam            = apvts.getRawParameterValue("mix");

    const auto& ids = getTargetParamIDs();
    for (int i = 0; i < kNumMacroTargets; ++i)
    {
        targetParams[static_cast<size_t>(i)] = apvts.getRawParameterValue(ids[static_cast<size_t>(i)]);
        apvts.addParameterListener(ids[static_cast<size_t>(i)], this);
    }

    apvts.addParameterListener("macro_sibilance", this);

    configureMacroCurves();
    applyMacroToTargets(macroSibilanceParam->load());

    // Default MIDI CC bindings
    midiCCMapper.bindCC(74, "macro_sibilance");
    midiCCMapper.bindCC(11, "mix");

    visualizer.setBipolarDeltaMode(false);
}

RedtailsDeEsserProcessor::~RedtailsDeEsserProcessor()
{
    apvts.removeParameterListener("macro_sibilance", this);
    for (const auto& id : getTargetParamIDs())
        apvts.removeParameterListener(id, this);
}

juce::AudioProcessorValueTreeState::ParameterLayout
RedtailsDeEsserProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Primary 2 Knobs
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "macro_sibilance", 1 },
        "Sibilance Control",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
        0.35f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "mix", 1 },
        "Dry / Wet",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    // 8 Slide-Out Drawer Targets
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "center_freq", 1 },
        "Center Freq",
        juce::NormalisableRange<float>(3500.0f, 11000.0f, 1.0f, 0.45f),
        6800.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "bandwidth_q", 1 },
        "Bandwidth Q",
        juce::NormalisableRange<float>(0.7f, 8.0f, 0.05f, 0.65f),
        2.1f,
        juce::AudioParameterFloatAttributes().withLabel("Q")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "threshold_db", 1 },
        "Threshold",
        juce::NormalisableRange<float>(-48.0f, 0.0f, 0.1f),
        -22.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "ratio", 1 },
        "Ratio",
        juce::NormalisableRange<float>(1.2f, 12.0f, 0.1f, 0.60f),
        4.0f,
        juce::AudioParameterFloatAttributes().withLabel(":1")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "attack_ms", 1 },
        "Attack",
        juce::NormalisableRange<float>(0.1f, 15.0f, 0.05f, 0.50f),
        1.2f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "release_ms", 1 },
        "Release",
        juce::NormalisableRange<float>(10.0f, 250.0f, 0.5f, 0.50f),
        55.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "lookahead_ms", 1 },
        "Lookahead",
        juce::NormalisableRange<float>(0.0f, 5.0f, 0.05f),
        1.8f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "max_range_db", 1 },
        "Max Range",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f),
        9.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    return { params.begin(), params.end() };
}

void RedtailsDeEsserProcessor::configureMacroCurves()
{
    // Morphs from Gentle Polish (0.0) -> Crisp Tame (1.0)
    macroController.configureTarget(kCenterFreq,  7400.0f, 5600.0f, 1.00f);
    macroController.configureTarget(kBandwidthQ,  2.50f,   1.45f,   1.00f);
    macroController.configureTarget(kThresholdDb, -14.0f,  -36.0f,  1.10f);
    macroController.configureTarget(kRatio,       2.4f,    8.5f,    1.15f);
    macroController.configureTarget(kAttackMs,    2.4f,    0.35f,   0.85f);
    macroController.configureTarget(kReleaseMs,   75.0f,   32.0f,   0.90f);
    macroController.configureTarget(kLookaheadMs, 0.8f,    3.6f,    1.00f);
    macroController.configureTarget(kMaxRangeDb,  4.5f,    16.5f,   1.10f);
}

void RedtailsDeEsserProcessor::applyMacroToTargets(float macroNormalized)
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

void RedtailsDeEsserProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == "macro_sibilance")
    {
        applyMacroToTargets(newValue);
        return;
    }

    if (isApplyingMacro.load(std::memory_order_acquire))
        return;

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

bool RedtailsDeEsserProcessor::isTargetOverridden(int index) const noexcept
{
    return macroController.isOverridden(index);
}

void RedtailsDeEsserProcessor::resetAllMacroOverrides()
{
    macroController.clearAllOverrides();
    applyMacroToTargets(macroSibilanceParam->load());
}

float RedtailsDeEsserProcessor::getMacroComputedValue(int index) const noexcept
{
    return macroController.evaluateTarget(index, macroSibilanceParam->load());
}

void RedtailsDeEsserProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = std::max(8000.0, sampleRate);

    const float initFreq = targetParams[kCenterFreq]->load();
    const float initQ    = targetParams[kBandwidthQ]->load();

    for (size_t ch = 0; ch < 2; ++ch)
    {
        sidechainDetectors[ch].prepare(currentSampleRate);
        sidechainDetectors[ch].setBandPass(initFreq, initQ);

        splitLowFilters[ch].prepare(currentSampleRate);
        splitLowFilters[ch].setLowPass(initFreq * 0.62, 0.7071067811865475);
    }

    lookaheadDelay.prepare(currentSampleRate, 10.0f);
    const float initLookaheadMs = targetParams[kLookaheadMs]->load();
    lookaheadDelay.setDelayMs(initLookaheadMs);

    lastReportedLatencySamples = static_cast<int>(std::round(initLookaheadMs * 0.001 * currentSampleRate));
    setLatencySamples(lastReportedLatencySamples);

    detectorEnvelope.prepare(currentSampleRate);
    detectorEnvelope.setAttackReleaseMs(targetParams[kAttackMs]->load(),
                                        targetParams[kReleaseMs]->load());

    constexpr double rampSeconds = 0.015;
    smoothCenterFreqHz.reset(currentSampleRate, rampSeconds);
    smoothBandwidthQ.reset(currentSampleRate, rampSeconds);
    smoothThresholdDb.reset(currentSampleRate, rampSeconds);
    smoothRatio.reset(currentSampleRate, rampSeconds);
    smoothAttackMs.reset(currentSampleRate, rampSeconds);
    smoothReleaseMs.reset(currentSampleRate, rampSeconds);
    smoothLookaheadMs.reset(currentSampleRate, rampSeconds);
    smoothMaxRangeDb.reset(currentSampleRate, rampSeconds);
    smoothMix.reset(currentSampleRate, rampSeconds);

    visualizer.prepare(currentSampleRate, samplesPerBlock);
    visualizer.setBipolarDeltaMode(false);
}

void RedtailsDeEsserProcessor::releaseResources()
{
    for (size_t ch = 0; ch < 2; ++ch)
    {
        sidechainDetectors[ch].reset();
        splitLowFilters[ch].reset();
    }
    lookaheadDelay.reset();
}

bool RedtailsDeEsserProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainIn.isDisabled() || mainOut.isDisabled())
        return false;

    return (mainIn == mainOut) && (mainIn == juce::AudioChannelSet::mono()
                                || mainIn == juce::AudioChannelSet::stereo());
}

void RedtailsDeEsserProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                            juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = std::min(2, buffer.getNumChannels());
    const int numSamples  = buffer.getNumSamples();
    if (numChannels == 0 || numSamples == 0)
        return;

    midiCCMapper.processMidiBuffer(midiMessages, apvts);

    const float targetLookaheadMs = targetParams[kLookaheadMs]->load();
    const int targetLatencySamples = static_cast<int>(std::round(targetLookaheadMs * 0.001 * currentSampleRate));
    if (targetLatencySamples != lastReportedLatencySamples)
    {
        lastReportedLatencySamples = targetLatencySamples;
        setLatencySamples(targetLatencySamples);
    }

    smoothCenterFreqHz.setTargetValue(targetParams[kCenterFreq]->load());
    smoothBandwidthQ.setTargetValue(targetParams[kBandwidthQ]->load());
    smoothThresholdDb.setTargetValue(targetParams[kThresholdDb]->load());
    smoothRatio.setTargetValue(targetParams[kRatio]->load());
    smoothAttackMs.setTargetValue(targetParams[kAttackMs]->load());
    smoothReleaseMs.setTargetValue(targetParams[kReleaseMs]->load());
    smoothLookaheadMs.setTargetValue(targetLookaheadMs);
    smoothMaxRangeDb.setTargetValue(targetParams[kMaxRangeDb]->load());
    smoothMix.setTargetValue(mixParam->load() * 0.01f);

    float lastCenterFreq = -1.0f;
    float lastQ          = -1.0f;
    float blockMaxGrDb   = 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        const float centerFreq  = smoothCenterFreqHz.getNextValue();
        const float bandwidthQ  = smoothBandwidthQ.getNextValue();
        const float thresholdDb = smoothThresholdDb.getNextValue();
        const float ratio       = smoothRatio.getNextValue();
        const float attackMs    = smoothAttackMs.getNextValue();
        const float releaseMs   = smoothReleaseMs.getNextValue();
        const float lookaheadMs = smoothLookaheadMs.getNextValue();
        const float maxRangeDb  = smoothMaxRangeDb.getNextValue();
        const float mix         = smoothMix.getNextValue();

        // Update biquad coefficients when frequency or Q moves
        if (std::abs(centerFreq - lastCenterFreq) > 0.25f || std::abs(bandwidthQ - lastQ) > 0.005f)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const size_t c = static_cast<size_t>(ch);
                sidechainDetectors[c].setBandPass(centerFreq, bandwidthQ);
                splitLowFilters[c].setLowPass(centerFreq * 0.62, 0.7071067811865475);
            }
            lastCenterFreq = centerFreq;
            lastQ          = bandwidthQ;
        }

        lookaheadDelay.setDelayMs(lookaheadMs);
        detectorEnvelope.setAttackReleaseMs(attackMs, releaseMs);

        // 1. Undelayed Sidechain Sibilance Detection (catches "S" and "T" transients early)
        float scPeak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float inSample = buffer.getSample(ch, n);
            const float scFiltered = sidechainDetectors[static_cast<size_t>(ch)].processSample(inSample);
            scPeak = std::max(scPeak, std::abs(scFiltered));
        }

        // Boost narrow-band detector energy slightly to match broadband threshold feel
        const float envLevel = detectorEnvelope.processSample(scPeak * 1.41421356f);
        const float detectorDb = juce::Decibels::gainToDecibels(std::max(envLevel, 1.0e-6f));

        // 2. Compute Gain Reduction via shared TransferCurves (clamped by MAX RANGE)
        const float rawGrDb     = redtails::dsp::TransferCurves::compressorGainDb(detectorDb, thresholdDb, ratio, 3.0f);
        const float clampedGrDb = std::clamp(rawGrDb, -maxRangeDb, 0.0f);
        const float highGainLin = juce::Decibels::decibelsToGain(clampedGrDb);

        // 3. Apply Gain Reduction to the High/Sibilant Band of the Lookahead-Delayed Audio
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const size_t c = static_cast<size_t>(ch);
            float* data = buffer.getWritePointer(ch);
            const float inputSample = data[n];

            const float delayedSample = lookaheadDelay.processSample(ch, inputSample);
            const float lowBand       = splitLowFilters[c].processSample(delayedSample);
            const float highBand      = delayedSample - lowBand;

            const float wetSample = lowBand + highBand * highGainLin;
            data[n] = delayedSample + mix * (wetSample - delayedSample);
        }

        const float effectiveGrDb = clampedGrDb * mix;
        blockMaxGrDb = std::min(blockMaxGrDb, effectiveGrDb);

        // Push unipolar gain reduction delta (<= 0 dB) to visualizer
        visualizer.pushDeltaSample(effectiveGrDb);
    }

    currentGrDb.store(blockMaxGrDb, std::memory_order_relaxed);
}

void RedtailsDeEsserProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsDeEsserProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RedtailsDeEsserProcessor();
}
