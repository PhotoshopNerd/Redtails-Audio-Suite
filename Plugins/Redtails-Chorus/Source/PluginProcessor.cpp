#include "PluginProcessor.h"
#include "PluginEditor.h"

RedtailsChorusAudioProcessor::RedtailsChorusAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    midiMapper.bindCC(1,  "depth");
    midiMapper.bindCC(74, "rate");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "voices");
    midiMapper.bindCC(21, "spread");
    midiMapper.bindCC(22, "highPass");
    midiMapper.bindCC(23, "tone");
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsChorusAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "depth", "Depth", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.55f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "rate", "Rate", juce::NormalisableRange<float>(0.05f, 5.0f, 0.01f, 0.45f), 0.75f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "voices", "Voices", juce::StringArray{ "2 Voices", "4 Voices" }, 1));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "spread", "Spread", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.85f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "highPass", "High-Pass", juce::NormalisableRange<float>(20.0f, 600.0f, 1.0f, 0.4f), 80.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "tone", "Tone", juce::NormalisableRange<float>(1500.0f, 18000.0f, 1.0f, 0.35f), 12000.0f));

    return { params.begin(), params.end() };
}

bool RedtailsChorusAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsChorusAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    lfo.prepare(sampleRate);
    delayL.prepare(static_cast<int>(sampleRate * 0.06));
    delayR.prepare(static_cast<int>(sampleRate * 0.06));
    hpL.prepare(sampleRate);
    hpR.prepare(sampleRate);
    lpL.prepare(sampleRate);
    lpR.prepare(sampleRate);

    smoothDepth.reset(sampleRate, 0.025);
    smoothRate.reset(sampleRate, 0.025);
    smoothMix.reset(sampleRate, 0.020);
    smoothSpread.reset(sampleRate, 0.025);

    smoothDepth.setCurrentAndTargetValue(apvts.getRawParameterValue("depth")->load());
    smoothRate.setCurrentAndTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothSpread.setCurrentAndTargetValue(apvts.getRawParameterValue("spread")->load());
}

void RedtailsChorusAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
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

    smoothDepth.setTargetValue(targetDepth);
    smoothRate.setTargetValue(apvts.getRawParameterValue("rate")->load());
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothSpread.setTargetValue(apvts.getRawParameterValue("spread")->load());

    const bool fourVoices = static_cast<int>(apvts.getRawParameterValue("voices")->load()) > 0;
    const float hpHz = apvts.getRawParameterValue("highPass")->load();
    const float lpHz = apvts.getRawParameterValue("tone")->load();
    hpL.setCutoffHz(hpHz);
    hpR.setCutoffHz(hpHz);
    lpL.setCutoffHz(lpHz);
    lpR.setCutoffHz(lpHz);

    const float srF = static_cast<float>(currentSampleRate);
    const float baseMs[4]  = { 11.2f, 15.7f, 19.3f, 23.8f };
    const float sweepSamp  = 0.0045f * srF;

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockPeak = 0.0f;
    float lastMod = 0.5f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        lfo.setRateHz(smoothRate.getNextValue());
        const float depth = smoothDepth.getNextValue();
        const float spread = smoothSpread.getNextValue();
        const float mix = smoothMix.getNextValue();

        delayL.push(dryL);
        delayR.push(dryR);

        const float s0 = lfo.sampleSineAtOffset(0.00f);
        const float s1 = lfo.sampleSineAtOffset(0.50f);
        const float s2 = lfo.sampleSineAtOffset(0.25f);
        const float s3 = lfo.sampleSineAtOffset(0.75f);
        lfo.advance();

        lastMod = 0.5f + 0.45f * s0 * depth;

        const float v0 = delayL.read(baseMs[0] * 0.001f * srF + s0 * depth * sweepSamp);
        const float v1 = delayR.read(baseMs[1] * 0.001f * srF + s1 * depth * sweepSamp);

        float wetL = v0;
        float wetR = v1;

        if (fourVoices) {
            const float v2 = delayL.read(baseMs[2] * 0.001f * srF + s2 * depth * sweepSamp);
            const float v3 = delayR.read(baseMs[3] * 0.001f * srF + s3 * depth * sweepSamp);
            wetL = 0.5f * (v0 + v2);
            wetR = 0.5f * (v1 + v3);
        }

        // Stereo spread (Mid/Side)
        const float mid  = 0.5f * (wetL + wetR);
        const float side = 0.5f * (wetL - wetR) * spread;
        wetL = lpL.process(hpL.process(mid + side));
        wetR = lpR.process(hpR.process(mid - side));

        chL[i] = dryL + (wetL - dryL) * mix;
        chR[i] = dryR + (wetR - dryR) * mix;

        blockPeak = std::max(blockPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
    }

    audioFIFO.push(blockPeak);
    modFIFO.push(lastMod);
}

void RedtailsChorusAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsChorusAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* RedtailsChorusAudioProcessor::createEditor() {
    return new RedtailsChorusAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsChorusAudioProcessor();
}
