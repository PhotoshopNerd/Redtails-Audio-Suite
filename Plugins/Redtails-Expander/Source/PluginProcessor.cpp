#include "PluginProcessor.h"
#include "PluginEditor.h"

SingleSuite::MacroController<RedtailsExpanderAudioProcessor::kNumMacroTargets>::SpecArray
RedtailsExpanderAudioProcessor::createMacroSpecs() {
    return {{
        { "thresh",  "THRESHOLD",    " dB",  -42.0f, -24.0f, 1.00f },
        { "ratio",   "RATIO",        " :1",    1.6f,   3.2f, 1.20f },
        { "knee",    "SOFT KNEE",    " dB",   10.0f,   4.0f, 0.85f },
        { "range",   "MAX RANGE",    " dB",  -16.0f, -34.0f, 1.10f },
        { "attack",  "ATTACK",       " ms",    5.0f,   1.2f, 0.60f },
        { "release", "RELEASE",      " ms",  220.0f,  75.0f, 0.65f },
        { "upPunch", "UPWARD PUNCH", "",       0.0f,  0.45f, 1.30f },
        { "scHpf",   "SC HPF",       " Hz",   90.0f, 130.0f, 1.00f }
    }};
}

RedtailsExpanderAudioProcessor::RedtailsExpanderAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout()),
      macroController(createMacroSpecs(), "macro")
{
    macroController.initializeAndAttach(apvts);

    midiMapper.bindCC(1,  "macro");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "thresh");
    midiMapper.bindCC(21, "ratio");
    midiMapper.bindCC(22, "knee");
    midiMapper.bindCC(23, "range");
    midiMapper.bindCC(24, "attack");
    midiMapper.bindCC(25, "release");
    midiMapper.bindCC(26, "upPunch");
    midiMapper.bindCC(27, "scHpf");
}

RedtailsExpanderAudioProcessor::~RedtailsExpanderAudioProcessor() {
    macroController.detach(apvts);
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsExpanderAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "macro", "Natural Silence -> Punchy Groove",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Dry / Wet Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "thresh", "Threshold", juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f), -35.7f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "ratio", "Ratio", juce::NormalisableRange<float>(1.1f, 8.0f, 0.05f, 0.5f), 2.05f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "knee", "Knee", juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 7.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "range", "Max Range", juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f), -21.7f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "attack", "Attack", juce::NormalisableRange<float>(0.1f, 80.0f, 0.1f, 0.45f), 3.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "release", "Release", juce::NormalisableRange<float>(15.0f, 1000.0f, 1.0f, 0.5f), 147.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "upPunch", "Upward Punch", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.11f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "scHpf", "SC HPF", juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f, 0.5f), 104.0f));

    return { params.begin(), params.end() };
}

bool RedtailsExpanderAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsExpanderAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    scHpfL.reset();
    scHpfR.reset();

    detectorEnv.prepare(sampleRate);
    detectorEnv.setTimesMs(0.35f, 45.0f);
    detectorEnv.reset(0.0f);

    gainDbSmoother.prepare(sampleRate);
    gainDbSmoother.reset(0.0f);

    smoothMix.reset(sampleRate, 0.015);
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());
}

void RedtailsExpanderAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const float threshDb  = apvts.getRawParameterValue("thresh")->load();
    const float ratio     = apvts.getRawParameterValue("ratio")->load();
    const float kneeDb    = apvts.getRawParameterValue("knee")->load();
    const float rangeDb   = apvts.getRawParameterValue("range")->load();
    const float attackMs  = apvts.getRawParameterValue("attack")->load();
    const float releaseMs = apvts.getRawParameterValue("release")->load();
    const float upPunch   = apvts.getRawParameterValue("upPunch")->load();
    const float scHpfHz   = apvts.getRawParameterValue("scHpf")->load();

    scHpfL.setHighPass(currentSampleRate, scHpfHz);
    scHpfR.setHighPass(currentSampleRate, scHpfHz);
    gainDbSmoother.setTimesMs(attackMs, releaseMs);
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockEnvPeak = 0.0f;
    float extremeDeltaDb = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        const float scL = scHpfL.process(dryL);
        const float scR = scHpfR.process(dryR);
        const float peakSc = std::max(std::abs(scL), std::abs(scR));
        const float env = detectorEnv.process(peakSc);
        const float envDb = SingleSuite::gainToDb(env);

        // Downward soft-knee expansion below threshold + gentle upward lift above threshold
        float targetGainDb = SingleSuite::TransferCurves::expanderGainDb(envDb, threshDb, ratio, kneeDb, rangeDb);
        if (upPunch > 0.001f && envDb > threshDb) {
            const float above = std::clamp((envDb - threshDb) * 0.35f, 0.0f, 5.5f);
            targetGainDb += upPunch * above;
        }

        const float smoothedDb = gainDbSmoother.process(targetGainDb);
        const float linGain = SingleSuite::dbToGain(smoothedDb);

        const float wetL = dryL * linGain;
        const float wetR = dryR * linGain;
        const float mix  = smoothMix.getNextValue();

        chL[i] = dryL + mix * (wetL - dryL);
        chR[i] = dryR + mix * (wetR - dryR);

        blockEnvPeak = std::max(blockEnvPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
        if (std::abs(smoothedDb) > std::abs(extremeDeltaDb))
            extremeDeltaDb = smoothedDb;
    }

    envFIFO.push(blockEnvPeak);
    grFIFO.push(extremeDeltaDb);
}

void RedtailsExpanderAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    macroController.saveOverrideMask(*xml);
    copyXmlToBinary(*xml, destData);
}

void RedtailsExpanderAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType())) {
        macroController.setInternalWrite(true);
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        macroController.loadOverrideMask(*xml, apvts.getRawParameterValue("macro")->load());
        macroController.setInternalWrite(false);
    }
}

juce::AudioProcessorEditor* RedtailsExpanderAudioProcessor::createEditor() {
    return new RedtailsExpanderAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsExpanderAudioProcessor();
}
