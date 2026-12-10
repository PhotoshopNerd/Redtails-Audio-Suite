#include "PluginProcessor.h"
#include "PluginEditor.h"

RedtailsTremoloAudioProcessor::RedtailsTremoloAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    midiMapper.bindCC(1,  "rate");
    midiMapper.bindCC(74, "depth");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "waveform");
    midiMapper.bindCC(21, "stereoPhase");
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsTremoloAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "rate", "Rate", juce::NormalisableRange<float>(0.25f, 16.0f, 0.01f, 0.45f), 4.2f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "depth", "Depth", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.65f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "waveform", "Waveform", juce::StringArray{ "Sine", "Triangle", "Square", "Ramp" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "stereoPhase", "Stereo Spread", juce::NormalisableRange<float>(0.0f, 180.0f, 1.0f), 0.0f));

    return { params.begin(), params.end() };
}

bool RedtailsTremoloAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsTremoloAudioProcessor::prepareToPlay(double sampleRate, int) {
    lfo.prepare(sampleRate);
    smoothRate.reset(sampleRate, 0.025);
    smoothDepth.reset(sampleRate, 0.020);
    smoothMix.reset(sampleRate, 0.020);
    smoothStereoPhase.reset(sampleRate, 0.030);

    smoothRate.setCurrentAndTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothDepth.setCurrentAndTargetValue(apvts.getRawParameterValue("depth")->load());
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothStereoPhase.setCurrentAndTargetValue(apvts.getRawParameterValue("stereoPhase")->load() / 360.0f);
}

void RedtailsTremoloAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const float baseDepth = apvts.getRawParameterValue("depth")->load();
    const float targetDepth = midiMapper.isSustainActive() ? std::min(1.0f, baseDepth * 1.35f + 0.15f) : baseDepth;

    smoothRate.setTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothDepth.setTargetValue(targetDepth);
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothStereoPhase.setTargetValue(apvts.getRawParameterValue("stereoPhase")->load() / 360.0f);

    const auto shape = static_cast<SingleSuite::LFOWaveform>(
        std::clamp(static_cast<int>(apvts.getRawParameterValue("waveform")->load()), 0, 3));

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockPeak = 0.0f;
    float lastGainL = 1.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        lfo.setRateHz(smoothRate.getNextValue());
        const float depth = smoothDepth.getNextValue();
        const float phaseOff = smoothStereoPhase.getNextValue();
        const float mix = smoothMix.getNextValue();

        float modL = 1.0f, modR = 1.0f;
        lfo.nextStereo(shape, phaseOff, modL, modR);

        const float gainL = 1.0f - depth * (1.0f - modL);
        const float gainR = 1.0f - depth * (1.0f - modR);
        lastGainL = gainL;

        const float wetL = dryL * gainL;
        const float wetR = dryR * gainR;

        chL[i] = dryL + (wetL - dryL) * mix;
        chR[i] = dryR + (wetR - dryR) * mix;

        blockPeak = std::max(blockPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
    }

    audioFIFO.push(blockPeak);
    modFIFO.push(lastGainL);
}

void RedtailsTremoloAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsTremoloAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* RedtailsTremoloAudioProcessor::createEditor() {
    return new RedtailsTremoloAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsTremoloAudioProcessor();
}
