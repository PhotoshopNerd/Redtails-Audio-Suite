#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray& RedtailsDelayAudioProcessor::getSyncDivisionLabels() {
    static const juce::StringArray labels {
        "1/16", "1/8T", "1/8", "1/8d", "1/4T", "1/4", "1/4d", "1/2T", "1/2", "1/2d", "1/1"
    };
    return labels;
}

float RedtailsDelayAudioProcessor::getSyncDivisionBeats(int index) noexcept {
    static constexpr std::array<float, kNumSyncDivisions> beats {
        0.25f,         // 1/16
        1.0f / 3.0f,   // 1/8T
        0.5f,          // 1/8
        0.75f,         // 1/8d
        2.0f / 3.0f,   // 1/4T
        1.0f,          // 1/4
        1.5f,          // 1/4d
        4.0f / 3.0f,   // 1/2T
        2.0f,          // 1/2
        3.0f,          // 1/2d
        4.0f           // 1/1
    };
    const int clamped = std::clamp(index, 0, kNumSyncDivisions - 1);
    return beats[static_cast<size_t>(clamped)];
}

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
    midiMapper.bindCC(23, "bpmSync");
    midiMapper.bindCC(24, "syncDiv");
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsDelayAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "timeMs", "Time", juce::NormalisableRange<float>(20.0f, 1200.0f, 1.0f, 0.45f), 350.0f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "syncDiv", "Sync Division", getSyncDivisionLabels(), 5)); // Default: 1/4
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "bpmSync", "BPM Sync", true)); // Default: ON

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

float RedtailsDelayAudioProcessor::computeActiveDelayMs(double hostBpm) const noexcept {
    const bool synced = apvts.getRawParameterValue("bpmSync")->load() > 0.5f;
    if (!synced)
        return apvts.getRawParameterValue("timeMs")->load();

    const double safeBpm = std::clamp(hostBpm, 20.0, 300.0);
    const int divIndex = static_cast<int>(std::round(apvts.getRawParameterValue("syncDiv")->load()));
    const double quarterMs = 60000.0 / safeBpm;
    const float syncedMs = static_cast<float>(quarterMs * static_cast<double>(getSyncDivisionBeats(divIndex)));
    // Keep safely within DelayEngine's 1.5 s delay line buffer
    return std::clamp(syncedMs, 20.0f, 1450.0f);
}

bool RedtailsDelayAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsDelayAudioProcessor::prepareToPlay(double sampleRate, int) {
    SingleSuite::FX::DelayEngine::Parameters initParams;
    initParams.timeMs    = computeActiveDelayMs(lastKnownBpm);
    initParams.feedback  = apvts.getRawParameterValue("feedback")->load();
    initParams.mix       = apvts.getRawParameterValue("mix")->load();
    initParams.pingPong  = apvts.getRawParameterValue("pingPong")->load() > 0.5f;
    initParams.lowCutHz  = apvts.getRawParameterValue("lowCut")->load();
    initParams.highCutHz = apvts.getRawParameterValue("highCut")->load();

    delayEngine.setParameters(initParams);
    delayEngine.prepare(sampleRate);
}

void RedtailsDelayAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    if (buffer.getNumChannels() < 2 || buffer.getNumSamples() == 0)
        return;

    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto bpm = pos->getBpm()) {
                if (*bpm > 1.0)
                    lastKnownBpm = *bpm;
            }
        }
    }

    SingleSuite::FX::DelayEngine::Parameters p;
    p.timeMs      = computeActiveDelayMs(lastKnownBpm);
    p.feedback    = apvts.getRawParameterValue("feedback")->load();
    p.mix         = apvts.getRawParameterValue("mix")->load();
    p.pingPong    = apvts.getRawParameterValue("pingPong")->load() > 0.5f;
    p.lowCutHz    = apvts.getRawParameterValue("lowCut")->load();
    p.highCutHz   = apvts.getRawParameterValue("highCut")->load();
    p.sustainHold = midiMapper.isSustainActive();

    delayEngine.setParameters(p);
    const auto telemetry = delayEngine.process(buffer, getTotalNumInputChannels());

    vizDelayMs.store(p.timeMs, std::memory_order_relaxed);
    vizFeedback.store(telemetry.activeFeedback, std::memory_order_relaxed);
    vizPingPong.store(p.pingPong, std::memory_order_relaxed);
    audioFIFO.push(telemetry.blockPeak);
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
