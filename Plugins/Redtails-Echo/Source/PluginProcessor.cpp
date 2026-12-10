#include "PluginProcessor.h"
#include "PluginEditor.h"

RedtailsEchoAudioProcessor::RedtailsEchoAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    midiMapper.bindCC(1,  "spaceMs");
    midiMapper.bindCC(74, "repeats");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "tapeAge");
    midiMapper.bindCC(21, "damping");
    midiMapper.bindCC(22, "ducking");
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsEchoAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "spaceMs", "Space", juce::NormalisableRange<float>(40.0f, 1000.0f, 1.0f, 0.45f), 420.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "repeats", "Repeats", juce::NormalisableRange<float>(0.0f, 0.92f, 0.001f), 0.52f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.38f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "tapeAge", "Tape Age", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.35f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "damping", "Damping", juce::NormalisableRange<float>(800.0f, 12000.0f, 1.0f, 0.35f), 3600.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "ducking", "Ducking", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.25f));

    return { params.begin(), params.end() };
}

bool RedtailsEchoAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsEchoAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    wowLfo.prepare(sampleRate);
    wowLfo.setRateHz(0.55f);

    delayL.prepare(static_cast<int>(sampleRate * 1.4));
    delayR.prepare(static_cast<int>(sampleRate * 1.4));

    const float initSamp = apvts.getRawParameterValue("spaceMs")->load() * 0.001f * static_cast<float>(sampleRate);
    tapL.prepare(sampleRate, 35.0f);
    tapR.prepare(sampleRate, 35.0f);
    tapL.reset(initSamp);
    tapR.reset(initSamp * 1.015f); // Subtle vintage stereo head offset

    hpL.prepare(sampleRate);
    hpR.prepare(sampleRate);
    hpL.setCutoffHz(120.0f);
    hpR.setCutoffHz(120.0f);

    dampL.prepare(sampleRate);
    dampR.prepare(sampleRate);

    smoothRepeats.reset(sampleRate, 0.025);
    smoothMix.reset(sampleRate, 0.020);
    smoothAge.reset(sampleRate, 0.030);
    smoothDucking.reset(sampleRate, 0.025);

    smoothRepeats.setCurrentAndTargetValue(apvts.getRawParameterValue("repeats")->load());
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothAge.setCurrentAndTargetValue(apvts.getRawParameterValue("tapeAge")->load());
    smoothDucking.setCurrentAndTargetValue(apvts.getRawParameterValue("ducking")->load());

    duckEnv = 0.0f;
    duckAttackCoeff  = 1.0f - std::exp(-1.0f / (0.008f * static_cast<float>(sampleRate)));
    duckReleaseCoeff = 1.0f - std::exp(-1.0f / (0.220f * static_cast<float>(sampleRate)));
}

void RedtailsEchoAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const float spaceMs = apvts.getRawParameterValue("spaceMs")->load();
    const float baseRep = apvts.getRawParameterValue("repeats")->load();
    const float targetRep = midiMapper.isSustainActive() ? 0.96f : baseRep;

    vizDelayMs.store(spaceMs, std::memory_order_relaxed);
    vizFeedback.store(targetRep, std::memory_order_relaxed);
    vizPingPong.store(false, std::memory_order_relaxed);

    const float srF = static_cast<float>(currentSampleRate);
    const float delaySamp = spaceMs * 0.001f * srF;
    tapL.setTarget(delaySamp);
    tapR.setTarget(delaySamp * 1.015f);

    smoothRepeats.setTargetValue(targetRep);
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothAge.setTargetValue(apvts.getRawParameterValue("tapeAge")->load());
    smoothDucking.setTargetValue(apvts.getRawParameterValue("ducking")->load());

    const float dampHz = apvts.getRawParameterValue("damping")->load();
    dampL.setCutoffHz(dampHz);
    dampR.setCutoffHz(dampHz);

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockPeak = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        const float rep  = smoothRepeats.getNextValue();
        const float mix  = smoothMix.getNextValue();
        const float age  = smoothAge.getNextValue();
        const float duck = smoothDucking.getNextValue();

        // Subtle tape wow/flutter modulation scaled by Tape Age
        float wL = 0.5f, wR = 0.5f;
        wowLfo.nextStereo(SingleSuite::LFOWaveform::Sine, 0.31f, wL, wR);
        const float modSampL = (wL - 0.5f) * age * 0.0028f * srF;
        const float modSampR = (wR - 0.5f) * age * 0.0028f * srF;

        const float rawL = tapL.read(delayL, modSampL);
        const float rawR = tapR.read(delayR, modSampR);

        // Warm tape saturation + damping inside feedback loop
        const float satDrive = 1.0f + age * 1.6f;
        const float invSat = 1.0f / std::tanh(satDrive);
        const float wetL = dampL.process(hpL.process(std::tanh(rawL * satDrive) * invSat));
        const float wetR = dampR.process(hpR.process(std::tanh(rawR * satDrive) * invSat));

        delayL.push(std::tanh(dryL + wetL * rep));
        delayR.push(std::tanh(dryR + wetR * rep));

        // Sidechain ducking envelope on dry input
        const float inAbs = std::max(std::abs(dryL), std::abs(dryR));
        const float coeff = (inAbs > duckEnv) ? duckAttackCoeff : duckReleaseCoeff;
        duckEnv += coeff * (inAbs - duckEnv);
        const float duckGain = 1.0f / (1.0f + duckEnv * duck * 8.0f);

        const float dryGain = std::cos(mix * juce::MathConstants<float>::halfPi);
        const float wetGain = std::sin(mix * juce::MathConstants<float>::halfPi) * duckGain;

        chL[i] = dryL * dryGain + wetL * wetGain;
        chR[i] = dryR * dryGain + wetR * wetGain;

        blockPeak = std::max(blockPeak, inAbs);
    }

    audioFIFO.push(blockPeak);
}

void RedtailsEchoAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsEchoAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* RedtailsEchoAudioProcessor::createEditor() {
    return new RedtailsEchoAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsEchoAudioProcessor();
}
