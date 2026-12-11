#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

RedtailsFilterProcessor::RedtailsFilterProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "RedtailsFilterState", createParameterLayout())
{
    cutoffParam     = apvts.getRawParameterValue("cutoff");
    resonanceParam  = apvts.getRawParameterValue("resonance");
    mixParam        = apvts.getRawParameterValue("mix");
    filterTypeParam = apvts.getRawParameterValue("filter_type");
    envSensParam    = apvts.getRawParameterValue("env_sens");
    lfoDepthParam   = apvts.getRawParameterValue("lfo_depth");
    lfoRateParam    = apvts.getRawParameterValue("lfo_rate");

    // Map MIDI CC 74 (Brightness) directly to CUTOFF, CC 71 to RESONANCE, CC 11 to MIX
    midiCCMapper.bindCC(74, "cutoff");
    midiCCMapper.bindCC(71, "resonance");
    midiCCMapper.bindCC(11, "mix");

    for (size_t i = 0; i < kScopePoints; ++i)
    {
        envRing[i].store(0.0f, std::memory_order_relaxed);
        cutoffRing[i].store(0.45f, std::memory_order_relaxed);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout
RedtailsFilterProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Primary 3 Knobs
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "cutoff", 1 },
        "Cutoff",
        juce::NormalisableRange<float>(100.0f, 12000.0f, 0.1f, 0.30f),
        1200.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "resonance", 1 },
        "Resonance",
        juce::NormalisableRange<float>(0.7f, 12.0f, 0.01f, 0.55f),
        1.8f,
        juce::AudioParameterFloatAttributes().withLabel("Q")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "mix", 1 },
        "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    // Slide-Out Drawer Controls
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "filter_type", 1 },
        "Filter Type",
        juce::StringArray { "Low-Pass", "Band-Pass", "High-Pass" },
        0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "env_sens", 1 },
        "Env Sens",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.5f),
        45.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "lfo_depth", 1 },
        "LFO Depth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f),
        25.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "lfo_rate", 1 },
        "LFO Rate",
        juce::NormalisableRange<float>(0.05f, 12.0f, 0.01f, 0.40f),
        1.20f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));

    return { params.begin(), params.end() };
}

void RedtailsFilterProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = std::max(8000.0, sampleRate);

    resonantFilter.prepare(currentSampleRate);
    lfo.prepare(currentSampleRate);
    envelopeFollower.prepare(currentSampleRate);
    envelopeFollower.setAttackReleaseMs(4.5f, 95.0f);

    constexpr double rampSeconds = 0.015;
    smoothCutoffHz.reset(currentSampleRate, rampSeconds);
    smoothResonanceQ.reset(currentSampleRate, rampSeconds);
    smoothMix.reset(currentSampleRate, rampSeconds);
    smoothEnvSens.reset(currentSampleRate, rampSeconds);
    smoothLfoDepth.reset(currentSampleRate, rampSeconds);
    smoothLfoRateHz.reset(currentSampleRate, rampSeconds);

    // ~60 Hz scope update rate regardless of host sample rate
    scopeDecimationPeriod  = std::max(64, static_cast<int>(currentSampleRate / 60.0));
    scopeDecimationCounter = 0;
    pendingEnvPeak         = 0.0f;
    pendingCutoffSum       = 0.0f;
    pendingCutoffCount     = 0;
}

void RedtailsFilterProcessor::releaseResources()
{
    resonantFilter.reset();
}

bool RedtailsFilterProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainIn.isDisabled() || mainOut.isDisabled())
        return false;

    return (mainIn == mainOut) && (mainIn == juce::AudioChannelSet::mono()
                                || mainIn == juce::AudioChannelSet::stereo());
}

void RedtailsFilterProcessor::pushScopePoint(float envPeak, float cutoffHz) noexcept
{
    // Normalize cutoff logarithmically across 100 Hz .. 12 kHz for the visualizer trace
    constexpr float minHz = 100.0f;
    constexpr float maxHz = 12000.0f;
    const float clampedHz = std::clamp(cutoffHz, minHz, maxHz);
    const float logNorm   = std::log(clampedHz / minHz) / std::log(maxHz / minHz);

    const int writeIdx = ringWriteIndex.load(std::memory_order_relaxed);
    const size_t slot  = static_cast<size_t>(writeIdx % kScopePoints);

    envRing[slot].store(std::clamp(envPeak, 0.0f, 1.0f), std::memory_order_relaxed);
    cutoffRing[slot].store(std::clamp(logNorm, 0.0f, 1.0f), std::memory_order_relaxed);

    ringWriteIndex.store((writeIdx + 1) % kScopePoints, std::memory_order_release);
}

void RedtailsFilterProcessor::copyScopeHistory(std::array<float, kScopePoints>& envOut,
                                               std::array<float, kScopePoints>& cutoffNormOut) const noexcept
{
    const int head = ringWriteIndex.load(std::memory_order_acquire);
    for (int i = 0; i < kScopePoints; ++i)
    {
        const size_t idx = static_cast<size_t>((head + i) % kScopePoints);
        envOut[static_cast<size_t>(i)]        = envRing[idx].load(std::memory_order_relaxed);
        cutoffNormOut[static_cast<size_t>(i)] = cutoffRing[idx].load(std::memory_order_relaxed);
    }
}

void RedtailsFilterProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = std::min(2, buffer.getNumChannels());
    const int numSamples  = buffer.getNumSamples();
    if (numChannels == 0 || numSamples == 0)
        return;

    // Route incoming MIDI CC messages (CC 74 -> Cutoff, etc.)
    midiCCMapper.processMidiBuffer(midiMessages, apvts);

    // Update SVF filter mode from drawer ComboBox
    const int modeIdx = static_cast<int>(filterTypeParam->load());
    switch (modeIdx)
    {
        case 1:  resonantFilter.setType(redtails::dsp::FilterType::BandPass); break;
        case 2:  resonantFilter.setType(redtails::dsp::FilterType::HighPass); break;
        default: resonantFilter.setType(redtails::dsp::FilterType::LowPass);  break;
    }

    smoothCutoffHz.setTargetValue(cutoffParam->load());
    smoothResonanceQ.setTargetValue(resonanceParam->load());
    smoothMix.setTargetValue(mixParam->load() * 0.01f);
    smoothEnvSens.setTargetValue(envSensParam->load() * 0.01f);
    smoothLfoDepth.setTargetValue(lfoDepthParam->load() * 0.01f);
    smoothLfoRateHz.setTargetValue(lfoRateParam->load());

    const float maxSafeCutoff = static_cast<float>(currentSampleRate * 0.46);
    float lastModCutoff = smoothCutoffHz.getCurrentValue();
    float lastQ         = smoothResonanceQ.getCurrentValue();

    for (int n = 0; n < numSamples; ++n)
    {
        const float baseCutoff = smoothCutoffHz.getNextValue();
        const float resQ       = smoothResonanceQ.getNextValue();
        const float mix        = smoothMix.getNextValue();
        const float envSens    = smoothEnvSens.getNextValue();
        const float lfoDepth   = smoothLfoDepth.getNextValue();
        const float lfoRate    = smoothLfoRateHz.getNextValue();

        // Stereo-linked detector input
        float detectorIn = std::abs(buffer.getSample(0, n));
        if (numChannels > 1)
            detectorIn = 0.5f * (detectorIn + std::abs(buffer.getSample(1, n)));

        // Envelope follower (auto-wah response with soft knee compression on hot peaks)
        const float envRaw   = envelopeFollower.processSample(detectorIn);
        const float envNorm  = std::tanh(envRaw * 3.2f);

        // Quadrature LFO sweep
        lfo.setFrequency(lfoRate);
        const float lfoWave  = lfo.processSample(); // [-1.0, +1.0]

        // Combine envelope & LFO modulation in musical octave space
        const float octaveMod = (envNorm * envSens * 4.5f) + (lfoWave * lfoDepth * 3.0f);
        const float modCutoff = std::clamp(baseCutoff * std::exp2(octaveMod), 25.0f, maxSafeCutoff);

        resonantFilter.setCutoffAndResonance(static_cast<double>(modCutoff), static_cast<double>(resQ));

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            const float dry = data[n];
            const float wet = resonantFilter.processSample(ch, dry);
            data[n] = dry + mix * (wet - dry);
        }

        lastModCutoff = modCutoff;
        lastQ         = resQ;

        // Accumulate scope telemetry
        pendingEnvPeak = std::max(pendingEnvPeak, envNorm);
        pendingCutoffSum += modCutoff;
        ++pendingCutoffCount;

        if (++scopeDecimationCounter >= scopeDecimationPeriod)
        {
            const float avgCutoff = pendingCutoffCount > 0
                                        ? (pendingCutoffSum / static_cast<float>(pendingCutoffCount))
                                        : modCutoff;
            pushScopePoint(pendingEnvPeak, avgCutoff);

            scopeDecimationCounter = 0;
            pendingEnvPeak         = 0.0f;
            pendingCutoffSum       = 0.0f;
            pendingCutoffCount     = 0;
        }
    }

    currentModCutoffHz.store(lastModCutoff, std::memory_order_relaxed);
    currentResonanceQ.store(lastQ, std::memory_order_relaxed);
}

void RedtailsFilterProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsFilterProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RedtailsFilterProcessor();
}
