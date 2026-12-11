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
    phaserEngine.prepare(sampleRate);
}

void RedtailsPhaserAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    if (buffer.getNumChannels() < 2 || buffer.getNumSamples() == 0)
        return;

    const int stageIdx = std::clamp(static_cast<int>(apvts.getRawParameterValue("stages")->load()), 0, 2);

    SingleSuite::FX::PhaserEngine::Parameters p;
    p.sweep        = apvts.getRawParameterValue("sweep")->load();
    p.feedback     = apvts.getRawParameterValue("feedback")->load();
    p.mix          = apvts.getRawParameterValue("mix")->load();
    p.numStages    = (stageIdx == 0) ? 4 : (stageIdx == 1 ? 6 : 8);
    p.rateHz       = apvts.getRawParameterValue("rate")->load();
    p.centerFreqHz = apvts.getRawParameterValue("centerFreq")->load();
    p.sustainBoost = midiMapper.isSustainActive();

    phaserEngine.setParameters(p);
    const auto telemetry = phaserEngine.process(buffer, getTotalNumInputChannels());

    audioFIFO.push(telemetry.blockPeak);
    modFIFO.push(telemetry.lastMod);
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
