#include "PluginProcessor.h"
#include "PluginEditor.h"

RedtailsFlangerAudioProcessor::RedtailsFlangerAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    midiMapper.bindCC(1,  "sweep");
    midiMapper.bindCC(74, "jet");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "rate");
    midiMapper.bindCC(21, "manual");
    midiMapper.bindCC(22, "polarity");
    midiMapper.bindCC(23, "stereo");
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsFlangerAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "sweep", "Sweep", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.65f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "jet", "Jet", juce::NormalisableRange<float>(0.0f, 0.90f, 0.001f), 0.55f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "rate", "Rate", juce::NormalisableRange<float>(0.05f, 5.0f, 0.01f, 0.45f), 0.35f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "manual", "Manual", juce::NormalisableRange<float>(0.5f, 6.0f, 0.05f), 1.8f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "polarity", "Polarity", juce::StringArray{ "Positive", "Negative" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "stereo", "Stereo", juce::NormalisableRange<float>(0.0f, 180.0f, 1.0f), 60.0f));

    return { params.begin(), params.end() };
}

bool RedtailsFlangerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsFlangerAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    lfo.prepare(sampleRate);
    delayL.prepare(static_cast<int>(sampleRate * 0.03));
    delayR.prepare(static_cast<int>(sampleRate * 0.03));
    fbL = fbR = 0.0f;

    smoothSweep.reset(sampleRate, 0.025);
    smoothJet.reset(sampleRate, 0.025);
    smoothMix.reset(sampleRate, 0.020);
    smoothRate.reset(sampleRate, 0.025);
    smoothManual.reset(sampleRate, 0.030);
    smoothStereo.reset(sampleRate, 0.030);

    smoothSweep.setCurrentAndTargetValue(apvts.getRawParameterValue("sweep")->load());
    smoothJet.setCurrentAndTargetValue(apvts.getRawParameterValue("jet")->load());
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothRate.setCurrentAndTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothManual.setCurrentAndTargetValue(apvts.getRawParameterValue("manual")->load());
    smoothStereo.setCurrentAndTargetValue(apvts.getRawParameterValue("stereo")->load() / 360.0f);
}

void RedtailsFlangerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const float baseJet = apvts.getRawParameterValue("jet")->load();
    const float targetJet = midiMapper.isSustainActive() ? std::min(0.92f, baseJet + 0.25f) : baseJet;

    smoothSweep.setTargetValue(apvts.getRawParameterValue("sweep")->load());
    smoothJet.setTargetValue(targetJet);
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothRate.setTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothManual.setTargetValue(apvts.getRawParameterValue("manual")->load());
    smoothStereo.setTargetValue(apvts.getRawParameterValue("stereo")->load() / 360.0f);

    const float polSign = (static_cast<int>(apvts.getRawParameterValue("polarity")->load()) == 0) ? 1.0f : -1.0f;
    const float srF = static_cast<float>(currentSampleRate);

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockPeak = 0.0f;
    float lastMod = 0.5f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        lfo.setRateHz(smoothRate.getNextValue());
        const float sweep = smoothSweep.getNextValue();
        const float jet = smoothJet.getNextValue();
        const float manualMs = smoothManual.getNextValue();
        const float stereoOff = smoothStereo.getNextValue();
        const float mix = smoothMix.getNextValue();

        float modL = 0.5f, modR = 0.5f;
        lfo.nextStereo(SingleSuite::LFOWaveform::Triangle, stereoOff, modL, modR);
        lastMod = 0.5f + (modL - 0.5f) * sweep;

        delayL.push(std::tanh(dryL + fbL * jet * polSign));
        delayR.push(std::tanh(dryR + fbR * jet * polSign));

        const float dL = (manualMs + modL * sweep * 5.0f) * 0.001f * srF;
        const float dR = (manualMs + modR * sweep * 5.0f) * 0.001f * srF;

        const float wetL = delayL.read(dL);
        const float wetR = delayR.read(dR);
        fbL = wetL;
        fbR = wetR;

        chL[i] = dryL + (wetL * polSign - dryL) * mix;
        chR[i] = dryR + (wetR * polSign - dryR) * mix;

        blockPeak = std::max(blockPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
    }

    audioFIFO.push(blockPeak);
    modFIFO.push(lastMod);
}

void RedtailsFlangerAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsFlangerAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* RedtailsFlangerAudioProcessor::createEditor() {
    return new RedtailsFlangerAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsFlangerAudioProcessor();
}
