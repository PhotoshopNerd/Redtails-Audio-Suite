#include "PluginProcessor.h"
#include "PluginEditor.h"

RedtailsVibratoAudioProcessor::RedtailsVibratoAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    midiMapper.bindCC(1,  "rate");
    midiMapper.bindCC(74, "depth");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "waveform");
    midiMapper.bindCC(21, "stereoOffset");
    midiMapper.bindCC(22, "tone");
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsVibratoAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "rate", "Rate", juce::NormalisableRange<float>(0.15f, 12.0f, 0.01f, 0.45f), 4.8f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "depth", "Depth", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.40f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "waveform", "Waveform", juce::StringArray{ "Sine", "Triangle", "Square", "Ramp" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "stereoOffset", "Stereo Offset", juce::NormalisableRange<float>(0.0f, 180.0f, 1.0f), 45.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "tone", "Tone", juce::NormalisableRange<float>(1000.0f, 18000.0f, 1.0f, 0.35f), 14000.0f));

    return { params.begin(), params.end() };
}

bool RedtailsVibratoAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsVibratoAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    lfo.prepare(sampleRate);
    delayL.prepare(static_cast<int>(sampleRate * 0.04));
    delayR.prepare(static_cast<int>(sampleRate * 0.04));
    toneL.prepare(sampleRate);
    toneR.prepare(sampleRate);

    smoothRate.reset(sampleRate, 0.025);
    smoothDepth.reset(sampleRate, 0.025);
    smoothMix.reset(sampleRate, 0.020);
    smoothStereo.reset(sampleRate, 0.030);

    smoothRate.setCurrentAndTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothDepth.setCurrentAndTargetValue(apvts.getRawParameterValue("depth")->load());
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothStereo.setCurrentAndTargetValue(apvts.getRawParameterValue("stereoOffset")->load() / 360.0f);
}

void RedtailsVibratoAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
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
    const float targetDepth = midiMapper.isSustainActive() ? std::min(1.0f, baseDepth * 1.4f + 0.15f) : baseDepth;

    smoothRate.setTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothDepth.setTargetValue(targetDepth);
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothStereo.setTargetValue(apvts.getRawParameterValue("stereoOffset")->load() / 360.0f);

    const float toneHz = apvts.getRawParameterValue("tone")->load();
    toneL.setCutoffHz(toneHz);
    toneR.setCutoffHz(toneHz);

    const auto shape = static_cast<SingleSuite::LFOWaveform>(
        std::clamp(static_cast<int>(apvts.getRawParameterValue("waveform")->load()), 0, 3));

    const float srF = static_cast<float>(currentSampleRate);
    const float baseDelaySamp = 0.007f * srF;  // 7 ms center
    const float maxSweepSamp  = 0.005f * srF;  // +/- 5 ms pitch modulation

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockPeak = 0.0f;
    float lastMod = 0.5f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        lfo.setRateHz(smoothRate.getNextValue());
        const float depth = smoothDepth.getNextValue();
        const float stereoOff = smoothStereo.getNextValue();
        const float mix = smoothMix.getNextValue();

        float modL = 0.5f, modR = 0.5f;
        lfo.nextStereo(shape, stereoOff, modL, modR);
        lastMod = 0.5f + (modL - 0.5f) * depth;

        delayL.push(dryL);
        delayR.push(dryR);

        const float dL = baseDelaySamp + (modL - 0.5f) * 2.0f * depth * maxSweepSamp;
        const float dR = baseDelaySamp + (modR - 0.5f) * 2.0f * depth * maxSweepSamp;

        const float wetL = toneL.process(delayL.read(dL));
        const float wetR = toneR.process(delayR.read(dR));

        chL[i] = dryL + (wetL - dryL) * mix;
        chR[i] = dryR + (wetR - dryR) * mix;

        blockPeak = std::max(blockPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
    }

    audioFIFO.push(blockPeak);
    modFIFO.push(lastMod);
}

void RedtailsVibratoAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsVibratoAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* RedtailsVibratoAudioProcessor::createEditor() {
    return new RedtailsVibratoAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsVibratoAudioProcessor();
}
