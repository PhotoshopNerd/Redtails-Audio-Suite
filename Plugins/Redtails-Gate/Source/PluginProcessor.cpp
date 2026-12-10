#include "PluginProcessor.h"
#include "PluginEditor.h"

SingleSuite::MacroController<RedtailsGateAudioProcessor::kNumMacroTargets>::SpecArray
RedtailsGateAudioProcessor::createMacroSpecs() {
    return {{
        { "thresh",     "THRESHOLD",  " dB",   -46.0f,   -22.0f, 1.00f },
        { "hysteresis", "HYSTERESIS", " dB",     4.5f,     2.0f, 1.00f },
        { "range",      "FLOOR",      " dB",   -18.0f,   -75.0f, 1.15f },
        { "attack",     "ATTACK",     " ms",     4.0f,    0.25f, 0.55f },
        { "hold",       "HOLD",       " ms",   120.0f,    18.0f, 0.65f },
        { "release",    "RELEASE",    " ms",   320.0f,    48.0f, 0.60f },
        { "scHpf",      "SC HPF",     " Hz",    80.0f,   140.0f, 1.00f },
        { "scLpf",      "SC LPF",     " Hz", 14000.0f,  9000.0f, 0.85f }
    }};
}

RedtailsGateAudioProcessor::RedtailsGateAudioProcessor()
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
    midiMapper.bindCC(21, "hysteresis");
    midiMapper.bindCC(22, "range");
    midiMapper.bindCC(23, "attack");
    midiMapper.bindCC(24, "hold");
    midiMapper.bindCC(25, "release");
    midiMapper.bindCC(26, "scHpf");
    midiMapper.bindCC(27, "scLpf");
}

RedtailsGateAudioProcessor::~RedtailsGateAudioProcessor() {
    macroController.detach(apvts);
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsGateAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "macro", "Gentle Cleanup -> Tight Staccato",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Dry / Wet Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "thresh", "Threshold", juce::NormalisableRange<float>(-70.0f, 0.0f, 0.1f), -37.6f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "hysteresis", "Hysteresis", juce::NormalisableRange<float>(0.0f, 12.0f, 0.1f), 3.6f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "range", "Floor", juce::NormalisableRange<float>(-80.0f, 0.0f, 0.1f), -35.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "attack", "Attack", juce::NormalisableRange<float>(0.05f, 50.0f, 0.05f, 0.45f), 1.9f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "hold", "Hold", juce::NormalisableRange<float>(0.0f, 500.0f, 1.0f, 0.5f), 68.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "release", "Release", juce::NormalisableRange<float>(10.0f, 1500.0f, 1.0f, 0.5f), 175.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "scHpf", "SC HPF", juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f, 0.5f), 101.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "scLpf", "SC LPF", juce::NormalisableRange<float>(1000.0f, 20000.0f, 10.0f, 0.45f), 12000.0f));

    return { params.begin(), params.end() };
}

bool RedtailsGateAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsGateAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    const int lookaheadSamp = static_cast<int>(std::round(sampleRate * 0.0025)); // 2.5 ms lookahead
    lookahead.prepare(lookaheadSamp + 64);
    lookahead.setDelaySamples(lookaheadSamp);
    setLatencySamples(lookaheadSamp);

    scHpfL.reset(); scHpfR.reset();
    scLpfL.reset(); scLpfR.reset();

    gainDbSmoother.prepare(sampleRate);
    gainDbSmoother.reset(0.0f);

    smoothMix.reset(sampleRate, 0.015);
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());

    gateOpen = false;
    holdCounter = 0;
}

void RedtailsGateAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const float threshDb     = apvts.getRawParameterValue("thresh")->load();
    const float hysteresisDb = apvts.getRawParameterValue("hysteresis")->load();
    const float rangeDb      = apvts.getRawParameterValue("range")->load();
    const float attackMs     = apvts.getRawParameterValue("attack")->load();
    const float holdMs       = apvts.getRawParameterValue("hold")->load();
    const float releaseMs    = apvts.getRawParameterValue("release")->load();
    const float scHpfHz      = apvts.getRawParameterValue("scHpf")->load();
    const float scLpfHz      = apvts.getRawParameterValue("scLpf")->load();

    scHpfL.setHighPass(currentSampleRate, scHpfHz);
    scHpfR.setHighPass(currentSampleRate, scHpfHz);
    scLpfL.setLowPass(currentSampleRate, scLpfHz);
    scLpfR.setLowPass(currentSampleRate, scLpfHz);

    // Note: in dB domain, opening gate goes from negative rangeDb UP toward 0 dB (attack),
    // and closing gate goes from 0 dB DOWN toward rangeDb (release).
    gainDbSmoother.setTimesMs(attackMs, releaseMs);
    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());

    const int holdSamples = static_cast<int>(holdMs * 0.001f * static_cast<float>(currentSampleRate));
    const float closeThreshDb = threshDb - hysteresisDb;
    const bool forceOpen = midiMapper.isSustainActive();

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockEnvPeak = 0.0f;
    float maxGrDb = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float rawL = chL[i];
        const float rawR = (numIn > 1) ? chR[i] : rawL;

        // Filtered sidechain detector (runs ahead of lookahead audio)
        const float scL = scLpfL.process(scHpfL.process(rawL));
        const float scR = scLpfR.process(scHpfR.process(rawR));
        const float detLevel = std::max(std::abs(scL), std::abs(scR));
        const float detDb = SingleSuite::gainToDb(detLevel);

        if (forceOpen || detDb >= threshDb) {
            gateOpen = true;
            holdCounter = holdSamples;
        } else if (gateOpen) {
            if (detDb >= closeThreshDb) {
                holdCounter = holdSamples;
            } else if (holdCounter > 0) {
                --holdCounter;
            } else {
                gateOpen = false;
            }
        }

        const float targetDb = gateOpen ? 0.0f : rangeDb;
        const float currentGainDb = gainDbSmoother.process(targetDb);
        const float linGain = SingleSuite::dbToGain(currentGainDb);

        float delL = 0.0f, delR = 0.0f;
        lookahead.process(rawL, rawR, delL, delR);

        const float wetL = delL * linGain;
        const float wetR = delR * linGain;
        const float mix  = smoothMix.getNextValue();

        chL[i] = delL + mix * (wetL - delL);
        chR[i] = delR + mix * (wetR - delR);

        blockEnvPeak = std::max(blockEnvPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
        if (currentGainDb < maxGrDb)
            maxGrDb = currentGainDb;
    }

    envFIFO.push(blockEnvPeak);
    grFIFO.push(maxGrDb);
}

void RedtailsGateAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    macroController.saveOverrideMask(*xml);
    copyXmlToBinary(*xml, destData);
}

void RedtailsGateAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType())) {
        macroController.setInternalWrite(true);
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        macroController.loadOverrideMask(*xml, apvts.getRawParameterValue("macro")->load());
        macroController.setInternalWrite(false);
    }
}

juce::AudioProcessorEditor* RedtailsGateAudioProcessor::createEditor() {
    return new RedtailsGateAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsGateAudioProcessor();
}
