#include "PluginProcessor.h"
#include "PluginEditor.h"

RedtailsPhaserAudioProcessor::RedtailsPhaserAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    midiMapper.bindCC(1,  "sweep");
    midiMapper.bindCC(74, "feedback");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "stages");
    midiMapper.bindCC(21, "rate");
    midiMapper.bindCC(22, "centerFreq");
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsPhaserAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "sweep", "Sweep", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.70f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "feedback", "Feedback", juce::NormalisableRange<float>(0.0f, 0.88f, 0.001f), 0.45f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "stages", "Stages", juce::StringArray{ "4 Stages", "6 Stages", "8 Stages" }, 1));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "rate", "Rate", juce::NormalisableRange<float>(0.05f, 6.0f, 0.01f, 0.45f), 0.45f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "centerFreq", "Center Freq", juce::NormalisableRange<float>(150.0f, 3500.0f, 1.0f, 0.35f), 750.0f));

    return { params.begin(), params.end() };
}

bool RedtailsPhaserAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsPhaserAudioProcessor::prepareToPlay(double sampleRate, int) {
    lfo.prepare(sampleRate);
    apL.prepare(sampleRate);
    apR.prepare(sampleRate);
    fbL = fbR = 0.0f;

    smoothSweep.reset(sampleRate, 0.025);
    smoothFeedback.reset(sampleRate, 0.025);
    smoothMix.reset(sampleRate, 0.020);
    smoothRate.reset(sampleRate, 0.025);
    smoothCenter.reset(sampleRate, 0.030);

    smoothSweep.setCurrentAndTargetValue(apvts.getRawParameterValue("sweep")->load());
    smoothFeedback.setCurrentAndTargetValue(apvts.getRawParameterValue("feedback")->load());
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothRate.setCurrentAndTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothCenter.setCurrentAndTargetValue(apvts.getRawParameterValue("centerFreq")->load());
}

void RedtailsPhaserAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const float baseFb = apvts.getRawParameterValue("feedback")->load();
    const float targetFb = midiMapper.isSustainActive() ? std::min(0.90f, baseFb + 0.28f) : baseFb;

    smoothSweep.setTargetValue(apvts.getRawParameterValue("sweep")->load());
    smoothFeedback.setTargetValue(targetFb);
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothRate.setTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothCenter.setTargetValue(apvts.getRawParameterValue("centerFreq")->load());

    const int stageIdx = std::clamp(static_cast<int>(apvts.getRawParameterValue("stages")->load()), 0, 2);
    const int numStages = (stageIdx == 0) ? 4 : (stageIdx == 1 ? 6 : 8);

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockPeak = 0.0f;
    float lastMod = 0.5f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        lfo.setRateHz(smoothRate.getNextValue());
        const float sweep = smoothSweep.getNextValue();
        const float fb = smoothFeedback.getNextValue();
        const float center = smoothCenter.getNextValue();
        const float mix = smoothMix.getNextValue();

        float modL = 0.5f, modR = 0.5f;
        lfo.nextStereo(SingleSuite::LFOWaveform::Sine, 0.25f, modL, modR);
        lastMod = 0.5f + (modL - 0.5f) * sweep;

        // Exponential frequency sweep (+/- 2.2 octaves at full sweep)
        const float freqL = center * std::pow(2.0f, (modL - 0.5f) * 4.4f * sweep);
        const float freqR = center * std::pow(2.0f, (modR - 0.5f) * 4.4f * sweep);

        const float wetL = apL.process(std::tanh(dryL + fbL * fb), freqL, numStages);
        const float wetR = apR.process(std::tanh(dryR + fbR * fb), freqR, numStages);
        fbL = wetL;
        fbR = wetR;

        chL[i] = dryL + (wetL - dryL) * mix;
        chR[i] = dryR + (wetR - dryR) * mix;

        blockPeak = std::max(blockPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
    }

    audioFIFO.push(blockPeak);
    modFIFO.push(lastMod);
}

void RedtailsPhaserAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsPhaserAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* RedtailsPhaserAudioProcessor::createEditor() {
    return new RedtailsPhaserAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsPhaserAudioProcessor();
}
