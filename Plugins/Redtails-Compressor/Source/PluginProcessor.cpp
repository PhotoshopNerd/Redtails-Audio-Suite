#include "PluginProcessor.h"
#include "PluginEditor.h"

SingleSuite::MacroController<RedtailsCompressorAudioProcessor::kNumMacroTargets>::SpecArray
RedtailsCompressorAudioProcessor::createMacroSpecs() {
    return {{
        { "thresh",  "THRESHOLD",    " dB", -26.0f, -15.0f, 1.00f },
        { "ratio",   "RATIO",        " :1",   2.2f,   5.5f, 1.25f },
        { "knee",    "SOFT KNEE",    " dB",  12.0f,   3.0f, 0.80f },
        { "attack",  "ATTACK",       " ms",  22.0f,   6.5f, 0.65f },
        { "release", "RELEASE",      " ms", 240.0f,  65.0f, 0.65f },
        { "autoRel", "AUTO-REL",     "",     0.75f,  0.35f, 1.00f },
        { "scHpf",   "SC HPF",       " Hz",  60.0f, 115.0f, 1.00f },
        { "sat",     "CLASS-A SAT",  "",     0.12f,  0.38f, 1.15f },
        { "makeup",  "MAKEUP",       " dB",   3.5f,   5.5f, 1.00f }
    }};
}

RedtailsCompressorAudioProcessor::RedtailsCompressorAudioProcessor()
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
    midiMapper.bindCC(23, "attack");
    midiMapper.bindCC(24, "release");
    midiMapper.bindCC(25, "autoRel");
    midiMapper.bindCC(26, "scHpf");
    midiMapper.bindCC(27, "sat");
    midiMapper.bindCC(28, "makeup");
}

RedtailsCompressorAudioProcessor::~RedtailsCompressorAudioProcessor() {
    macroController.detach(apvts);
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsCompressorAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "macro", "Velvet Leveler -> Punchy Glue",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Dry / Wet Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "thresh", "Threshold", juce::NormalisableRange<float>(-50.0f, 0.0f, 0.1f), -22.1f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "ratio", "Ratio", juce::NormalisableRange<float>(1.2f, 20.0f, 0.05f, 0.45f), 3.1f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "knee", "Knee", juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 8.1f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "attack", "Attack", juce::NormalisableRange<float>(0.1f, 120.0f, 0.1f, 0.45f), 14.2f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "release", "Release", juce::NormalisableRange<float>(15.0f, 1200.0f, 1.0f, 0.5f), 152.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "autoRel", "Auto-Release", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.61f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "scHpf", "SC HPF", juce::NormalisableRange<float>(20.0f, 350.0f, 1.0f, 0.5f), 79.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "sat", "Class-A Sat", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.20f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "makeup", "Makeup", juce::NormalisableRange<float>(-6.0f, 24.0f, 0.1f), 4.2f));

    return { params.begin(), params.end() };
}

bool RedtailsCompressorAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsCompressorAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    scHpfL.reset();
    scHpfR.reset();
    autoRelease.prepare(sampleRate);
    saturator.prepare(sampleRate);

    smoothMix.reset(sampleRate, 0.015);
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());

    smoothMakeup.reset(sampleRate, 0.020);
    smoothMakeup.setCurrentAndTargetValue(SingleSuite::dbToGain(apvts.getRawParameterValue("makeup")->load()));

    grEnvelopeDb = 0.0f;
}

void RedtailsCompressorAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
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
    const float attackMs  = apvts.getRawParameterValue("attack")->load();
    const float releaseMs = apvts.getRawParameterValue("release")->load();
    const float autoBlend = apvts.getRawParameterValue("autoRel")->load();
    const float scHpfHz   = apvts.getRawParameterValue("scHpf")->load();
    const float satDrive  = apvts.getRawParameterValue("sat")->load();
    const float makeupDb  = apvts.getRawParameterValue("makeup")->load();

    scHpfL.setHighPass(currentSampleRate, scHpfHz);
    scHpfR.setHighPass(currentSampleRate, scHpfHz);

    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothMakeup.setTargetValue(SingleSuite::dbToGain(makeupDb));

    const float srF = static_cast<float>(currentSampleRate);
    const float atkCoeff = std::exp(-1.0f / (std::max(0.00005f, attackMs * 0.001f) * srF));

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockEnvPeak = 0.0f;
    float maxGrDb = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        // Stereo-linked sidechain detector with HPF
        const float scL = scHpfL.process(dryL);
        const float scR = scHpfR.process(dryR);
        const float detLin = std::max(std::abs(scL), std::abs(scR));
        const float detDb  = SingleSuite::gainToDb(detLin);

        const float targetGainDb = SingleSuite::TransferCurves::compressorGainDb(detDb, threshDb, ratio, kneeDb);
        const float effRelMs     = autoRelease.computeEffectiveReleaseMs(detLin, releaseMs, autoBlend);
        const float relCoeff     = std::exp(-1.0f / (std::max(0.002f, effRelMs * 0.001f) * srF));

        // Note: targetGainDb <= 0; moving further negative is attack, returning toward 0 is release
        const float c = (targetGainDb < grEnvelopeDb) ? atkCoeff : relCoeff;
        grEnvelopeDb = targetGainDb + c * (grEnvelopeDb - targetGainDb);

        const float compGain = SingleSuite::dbToGain(grEnvelopeDb) * smoothMakeup.getNextValue();
        float wetL = dryL * compGain;
        float wetR = dryR * compGain;

        saturator.processStereo(wetL, wetR, satDrive);

        const float mix = smoothMix.getNextValue();
        chL[i] = dryL + mix * (wetL - dryL);
        chR[i] = dryR + mix * (wetR - dryR);

        blockEnvPeak = std::max(blockEnvPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
        if (grEnvelopeDb < maxGrDb)
            maxGrDb = grEnvelopeDb;
    }

    envFIFO.push(blockEnvPeak);
    grFIFO.push(maxGrDb);
}

void RedtailsCompressorAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    macroController.saveOverrideMask(*xml);
    copyXmlToBinary(*xml, destData);
}

void RedtailsCompressorAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType())) {
        macroController.setInternalWrite(true);
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        macroController.loadOverrideMask(*xml, apvts.getRawParameterValue("macro")->load());
        macroController.setInternalWrite(false);
    }
}

juce::AudioProcessorEditor* RedtailsCompressorAudioProcessor::createEditor() {
    return new RedtailsCompressorAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsCompressorAudioProcessor();
}
