#include "PluginProcessor.h"
#include "PluginEditor.h"

RedtailsDelayAudioProcessor::RedtailsDelayAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    midiMapper.bindCC(1,  "timeMs");
    midiMapper.bindCC(74, "feedback");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "pingPong");
    midiMapper.bindCC(21, "lowCut");
    midiMapper.bindCC(22, "highCut");
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsDelayAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "timeMs", "Time", juce::NormalisableRange<float>(20.0f, 1200.0f, 1.0f, 0.45f), 350.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "feedback", "Feedback", juce::NormalisableRange<float>(0.0f, 0.92f, 0.001f), 0.45f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "pingPong", "Ping-Pong", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "lowCut", "Low Cut", juce::NormalisableRange<float>(20.0f, 1000.0f, 1.0f, 0.4f), 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "highCut", "High Cut", juce::NormalisableRange<float>(1000.0f, 18000.0f, 1.0f, 0.35f), 9000.0f));

    return { params.begin(), params.end() };
}

bool RedtailsDelayAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsDelayAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    delayL.prepare(static_cast<int>(sampleRate * 1.5));
    delayR.prepare(static_cast<int>(sampleRate * 1.5));

    const float initSamp = apvts.getRawParameterValue("timeMs")->load() * 0.001f * static_cast<float>(sampleRate);
    tapL.prepare(sampleRate, 35.0f);
    tapR.prepare(sampleRate, 35.0f);
    tapL.reset(initSamp);
    tapR.reset(initSamp);

    hpL.prepare(sampleRate);
    hpR.prepare(sampleRate);
    lpL.prepare(sampleRate);
    lpR.prepare(sampleRate);

    smoothFeedback.reset(sampleRate, 0.025);
    smoothMix.reset(sampleRate, 0.020);
    smoothFeedback.setCurrentAndTargetValue(apvts.getRawParameterValue("feedback")->load());
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
}

void RedtailsDelayAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const float timeMs = apvts.getRawParameterValue("timeMs")->load();
    const float baseFb = apvts.getRawParameterValue("feedback")->load();
    const float targetFb = midiMapper.isSustainActive() ? 0.96f : baseFb;
    const bool pingPong = apvts.getRawParameterValue("pingPong")->load() > 0.5f;

    vizDelayMs.store(timeMs, std::memory_order_relaxed);
    vizFeedback.store(targetFb, std::memory_order_relaxed);
    vizPingPong.store(pingPong, std::memory_order_relaxed);

    const float srF = static_cast<float>(currentSampleRate);
    const float delaySamp = timeMs * 0.001f * srF;
    tapL.setTarget(delaySamp);
    tapR.setTarget(delaySamp);

    smoothFeedback.setTargetValue(targetFb);
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());

    const float lowHz  = apvts.getRawParameterValue("lowCut")->load();
    const float highHz = apvts.getRawParameterValue("highCut")->load();
    hpL.setCutoffHz(lowHz);
    hpR.setCutoffHz(lowHz);
    lpL.setCutoffHz(highHz);
    lpR.setCutoffHz(highHz);

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockPeak = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        const float fb  = smoothFeedback.getNextValue();
        const float mix = smoothMix.getNextValue();

        const float readL = lpL.process(hpL.process(tapL.read(delayL)));
        const float readR = lpR.process(hpR.process(tapR.read(delayR)));

        if (pingPong) {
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

        blockPeak = std::max(blockPeak, std::max(std::abs(dryL), std::abs(dryR)));
    }

    audioFIFO.push(blockPeak);
}

void RedtailsDelayAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsDelayAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* RedtailsDelayAudioProcessor::createEditor() {
    return new RedtailsDelayAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsDelayAudioProcessor();
}
