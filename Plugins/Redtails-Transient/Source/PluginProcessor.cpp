#include "PluginProcessor.h"
#include "PluginEditor.h"

SingleSuite::MacroController<RedtailsTransientAudioProcessor::kNumMacroTargets>::SpecArray
RedtailsTransientAudioProcessor::createMacroSpecs() {
    return {{
        { "attackGain",  "ATTACK",       " dB",   -7.5f,   10.5f, 1.00f },
        { "sustainGain", "SUSTAIN",      " dB",  -11.0f,    7.5f, 1.00f },
        { "atkSpeed",    "ATK WINDOW",   " ms",    8.0f,   18.0f, 1.00f },
        { "susSpeed",    "TAIL LENGTH",  " ms",   95.0f,  240.0f, 1.10f },
        { "focusHz",     "FOCUS HPF",    " Hz",  220.0f,  480.0f, 1.00f },
        { "sens",        "SENSITIVITY",  "",      0.85f,   1.35f, 1.00f },
        { "softClip",    "PEAK GUARD",   "",      0.15f,   0.65f, 1.20f },
        { "output",      "OUTPUT",       " dB",    1.5f,   -1.5f, 1.00f }
    }};
}

RedtailsTransientAudioProcessor::RedtailsTransientAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout()),
      macroController(createMacroSpecs(), "macro")
{
    macroController.initializeAndAttach(apvts);

    midiMapper.bindCC(1,  "macro");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "attackGain");
    midiMapper.bindCC(21, "sustainGain");
    midiMapper.bindCC(22, "atkSpeed");
    midiMapper.bindCC(23, "susSpeed");
    midiMapper.bindCC(24, "focusHz");
    midiMapper.bindCC(25, "sens");
    midiMapper.bindCC(26, "softClip");
    midiMapper.bindCC(27, "output");
}

RedtailsTransientAudioProcessor::~RedtailsTransientAudioProcessor() {
    macroController.detach(apvts);
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsTransientAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "macro", "Tight & Dry -> Explosive Smack",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Dry / Wet Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "attackGain", "Attack", juce::NormalisableRange<float>(-15.0f, 15.0f, 0.1f), 1.5f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "sustainGain", "Sustain", juce::NormalisableRange<float>(-15.0f, 15.0f, 0.1f), -1.75f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "atkSpeed", "Attack Window", juce::NormalisableRange<float>(2.0f, 40.0f, 0.1f), 13.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "susSpeed", "Tail Length", juce::NormalisableRange<float>(40.0f, 400.0f, 1.0f), 165.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "focusHz", "Focus HPF", juce::NormalisableRange<float>(20.0f, 2000.0f, 1.0f, 0.45f), 350.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "sens", "Sensitivity", juce::NormalisableRange<float>(0.25f, 2.5f, 0.01f), 1.10f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "softClip", "Peak Guard", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.37f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "output", "Output", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));

    return { params.begin(), params.end() };
}

bool RedtailsTransientAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsTransientAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    focusHpfL.reset();
    focusHpfR.reset();

    fastAtkEnv.prepare(sampleRate);
    slowAtkRefEnv.prepare(sampleRate);
    fastSusRefEnv.prepare(sampleRate);
    slowSusEnv.prepare(sampleRate);
    gainDeltaSmoother.prepare(sampleRate);
    outputClipper.prepare(sampleRate);

    fastAtkEnv.reset(0.0f);
    slowAtkRefEnv.reset(0.0f);
    fastSusRefEnv.reset(0.0f);
    slowSusEnv.reset(0.0f);
    gainDeltaSmoother.reset(0.0f);

    smoothMix.reset(sampleRate, 0.015);
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());

    smoothOutput.reset(sampleRate, 0.020);
    smoothOutput.setCurrentAndTargetValue(SingleSuite::dbToGain(apvts.getRawParameterValue("output")->load()));
}

void RedtailsTransientAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const float attackGainDb  = apvts.getRawParameterValue("attackGain")->load();
    const float sustainGainDb = apvts.getRawParameterValue("sustainGain")->load();
    const float atkSpeedMs    = apvts.getRawParameterValue("atkSpeed")->load();
    const float susSpeedMs    = apvts.getRawParameterValue("susSpeed")->load();
    const float focusHz       = apvts.getRawParameterValue("focusHz")->load();
    const float sensitivity   = apvts.getRawParameterValue("sens")->load();
    const float softClip      = apvts.getRawParameterValue("softClip")->load();
    const float outputDb      = apvts.getRawParameterValue("output")->load();

    focusHpfL.setHighPass(currentSampleRate, focusHz);
    focusHpfR.setHighPass(currentSampleRate, focusHz);

    // Level-independent differential envelope detectors
    fastAtkEnv.setTimesMs(0.35f, atkSpeedMs);
    slowAtkRefEnv.setTimesMs(atkSpeedMs, atkSpeedMs * 2.6f);

    fastSusRefEnv.setTimesMs(2.5f, 24.0f);
    slowSusEnv.setTimesMs(16.0f, susSpeedMs);

    gainDeltaSmoother.setTimesMs(0.8f, 18.0f);

    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothOutput.setTargetValue(SingleSuite::dbToGain(outputDb));

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockEnvPeak = 0.0f;
    float extremeDeltaDb = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        const float detL = focusHpfL.process(dryL);
        const float detR = focusHpfR.process(dryR);
        const float detLevel = std::max(std::abs(detL), std::abs(detR)) + 1.0e-5f;

        // 1. Attack transient detection (fast envelope surges above medium reference)
        const float eFastAtk = fastAtkEnv.process(detLevel);
        const float eSlowAtk = slowAtkRefEnv.process(detLevel);
        const float atkDiffDb = std::max(0.0f, SingleSuite::gainToDb(eFastAtk) - SingleSuite::gainToDb(eSlowAtk));
        const float atkNorm = std::clamp((atkDiffDb / 12.0f) * sensitivity, 0.0f, 1.35f);

        // 2. Sustain tail detection (slow decay tail remains higher than fast decay follower)
        const float eFastSus = fastSusRefEnv.process(detLevel);
        const float eSlowSus = slowSusEnv.process(detLevel);
        const float susDiffDb = std::max(0.0f, SingleSuite::gainToDb(eSlowSus) - SingleSuite::gainToDb(eFastSus));
        const float susNorm = std::clamp((susDiffDb / 14.0f) * sensitivity, 0.0f, 1.35f);

        const float rawDeltaDb = std::clamp(atkNorm * attackGainDb + susNorm * sustainGainDb, -18.0f, 18.0f);
        const float smoothedDeltaDb = gainDeltaSmoother.process(rawDeltaDb);

        const float dynGain = SingleSuite::dbToGain(smoothedDeltaDb) * smoothOutput.getNextValue();
        float wetL = dryL * dynGain;
        float wetR = dryR * dynGain;

        outputClipper.processStereo(wetL, wetR, softClip * 0.45f);

        const float mix = smoothMix.getNextValue();
        chL[i] = dryL + mix * (wetL - dryL);
        chR[i] = dryR + mix * (wetR - dryR);

        blockEnvPeak = std::max(blockEnvPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
        if (std::abs(smoothedDeltaDb) > std::abs(extremeDeltaDb))
            extremeDeltaDb = smoothedDeltaDb;
    }

    envFIFO.push(blockEnvPeak);
    grFIFO.push(extremeDeltaDb);
}

void RedtailsTransientAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    macroController.saveOverrideMask(*xml);
    copyXmlToBinary(*xml, destData);
}

void RedtailsTransientAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType())) {
        macroController.setInternalWrite(true);
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        macroController.loadOverrideMask(*xml, apvts.getRawParameterValue("macro")->load());
        macroController.setInternalWrite(false);
    }
}

juce::AudioProcessorEditor* RedtailsTransientAudioProcessor::createEditor() {
    return new RedtailsTransientAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsTransientAudioProcessor();
}
