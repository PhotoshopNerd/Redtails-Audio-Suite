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
    chorusEngine.prepare(sampleRate);
}

void RedtailsChorusAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    if (buffer.getNumChannels() < 2 || buffer.getNumSamples() == 0)
        return;

    SingleSuite::FX::ChorusEngine::Parameters p;
    p.depth        = apvts.getRawParameterValue("depth")->load();
    p.rateHz       = apvts.getRawParameterValue("rate")->load();
    p.mix          = apvts.getRawParameterValue("mix")->load();
    p.fourVoices   = static_cast<int>(apvts.getRawParameterValue("voices")->load()) > 0;
    p.spread       = apvts.getRawParameterValue("spread")->load();
    p.highPassHz   = apvts.getRawParameterValue("highPass")->load();
    p.toneHz       = apvts.getRawParameterValue("tone")->load();
    p.sustainBoost = midiMapper.isSustainActive();

    chorusEngine.setParameters(p);
    const auto telemetry = chorusEngine.process(buffer, getTotalNumInputChannels());

    audioFIFO.push(telemetry.blockPeak);
    modFIFO.push(telemetry.lastMod);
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
