#include "PluginProcessor.h"
#include "PluginEditor.h"

SingleSuite::MacroController<RedtailsLimiterAudioProcessor::kNumMacroTargets>::SpecArray
RedtailsLimiterAudioProcessor::createMacroSpecs() {
    return {{
        { "drive",      "INPUT DRIVE",  " dB",    2.0f,  10.5f, 1.15f },
        { "ceiling",    "CEILING",      " dBTP", -1.0f,  -0.3f, 1.00f },
        { "lookahead",  "LOOKAHEAD",    " ms",    2.0f,   1.2f, 1.00f },
        { "attack",     "ATTACK",       " ms",    0.6f,  0.15f, 0.65f },
        { "release",    "RELEASE",      " ms",  110.0f,  38.0f, 0.65f },
        { "autoRel",    "AUTO-REL",     "",      0.85f,  0.55f, 1.00f },
        { "clipper",    "SOFT CLIPPER", "",      0.10f,  0.55f, 1.20f },
        { "stereoLink", "STEREO LINK",  "",      0.85f,  0.65f, 1.00f }
    }};
}

RedtailsLimiterAudioProcessor::RedtailsLimiterAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout()),
      macroController(createMacroSpecs(), "macro")
{
    macroController.initializeAndAttach(apvts);

    midiMapper.bindCC(1,  "macro");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "drive");
    midiMapper.bindCC(21, "ceiling");
    midiMapper.bindCC(22, "lookahead");
    midiMapper.bindCC(23, "attack");
    midiMapper.bindCC(24, "release");
    midiMapper.bindCC(25, "autoRel");
    midiMapper.bindCC(26, "clipper");
    midiMapper.bindCC(27, "stereoLink");
}

RedtailsLimiterAudioProcessor::~RedtailsLimiterAudioProcessor() {
    macroController.detach(apvts);
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsLimiterAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "macro", "Transparent Master -> Loud & Dense",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.30f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Dry / Wet Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "drive", "Input Drive", juce::NormalisableRange<float>(0.0f, 18.0f, 0.1f), 4.1f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "ceiling", "Ceiling", juce::NormalisableRange<float>(-6.0f, 0.0f, 0.05f), -0.8f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "lookahead", "Lookahead", juce::NormalisableRange<float>(0.2f, 5.0f, 0.05f), 1.75f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "attack", "Attack", juce::NormalisableRange<float>(0.05f, 10.0f, 0.05f, 0.5f), 0.40f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "release", "Release", juce::NormalisableRange<float>(10.0f, 800.0f, 1.0f, 0.5f), 77.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "autoRel", "Auto-Release", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.76f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "clipper", "Soft Clipper", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.21f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "stereoLink", "Stereo Link", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.79f));

    return { params.begin(), params.end() };
}

bool RedtailsLimiterAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsLimiterAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    oversamplerL.reset();
    oversamplerR.reset();
    autoRelease.prepare(sampleRate);

    const int maxLookaheadSamp = static_cast<int>(std::ceil(sampleRate * 0.006)) + 32;
    lookahead.prepare(maxLookaheadSamp);

    const float initLaMs = apvts.getRawParameterValue("lookahead")->load();
    const int initLaSamp = static_cast<int>(std::round(initLaMs * 0.001f * static_cast<float>(sampleRate)));
    lookahead.setDelaySamples(initLaSamp);
    setLatencySamples(initLaSamp);

    smoothMix.reset(sampleRate, 0.015);
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());

    smoothDrive.reset(sampleRate, 0.020);
    smoothDrive.setCurrentAndTargetValue(SingleSuite::dbToGain(apvts.getRawParameterValue("drive")->load()));

    grEnvL = 1.0f;
    grEnvR = 1.0f;
}

void RedtailsLimiterAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const float driveDb     = apvts.getRawParameterValue("drive")->load();
    const float ceilingDb   = apvts.getRawParameterValue("ceiling")->load();
    const float lookaheadMs = apvts.getRawParameterValue("lookahead")->load();
    const float attackMs    = apvts.getRawParameterValue("attack")->load();
    const float releaseMs   = apvts.getRawParameterValue("release")->load();
    const float autoBlend   = apvts.getRawParameterValue("autoRel")->load();
    const float clipBlend   = apvts.getRawParameterValue("clipper")->load();
    const float stereoLink  = apvts.getRawParameterValue("stereoLink")->load();

    const int targetLaSamp = static_cast<int>(std::round(lookaheadMs * 0.001f * static_cast<float>(currentSampleRate)));
    if (targetLaSamp != lookahead.getDelaySamples()) {
        lookahead.setDelaySamples(targetLaSamp);
        setLatencySamples(targetLaSamp);
    }

    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());
    smoothDrive.setTargetValue(SingleSuite::dbToGain(driveDb));

    const float ceilLin = SingleSuite::dbToGain(ceilingDb);
    const float srF     = static_cast<float>(currentSampleRate);
    const float atkCoeff = std::exp(-1.0f / (std::max(0.00002f, attackMs * 0.001f) * srF));

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);

    float blockEnvPeak = 0.0f;
    float maxGrDb = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float rawL = chL[i];
        const float rawR = (numIn > 1) ? chR[i] : rawL;

        const float drv = smoothDrive.getNextValue();
        float drivenL = rawL * drv;
        float drivenR = rawR * drv;

        // 4x Oversampled Stage:
        // 1) Alias-free soft-knee micro-clipper (shaves ultra-fast spikes above 75% ceiling)
        // 2) Inter-sample True-Peak (ISP) measurement
        float osL[4], osR[4];
        oversamplerL.upsample4x(drivenL, osL);
        oversamplerR.upsample4x(drivenR, osR);

        float truePeakL = 0.0f;
        float truePeakR = 0.0f;

        const float clipKneeStart = ceilLin * (1.0f - 0.35f * clipBlend);
        for (int k = 0; k < 4; ++k) {
            if (clipBlend > 0.001f) {
                auto softClipSample = [&](float s) noexcept {
                    const float a = std::abs(s);
                    if (a <= clipKneeStart)
                        return s;
                    const float excess = (a - clipKneeStart) / std::max(1.0e-5f, ceilLin - clipKneeStart);
                    const float shaped = clipKneeStart + (ceilLin - clipKneeStart) * std::tanh(excess);
                    return std::copysign(shaped, s);
                };
                osL[k] = osL[k] + clipBlend * (softClipSample(osL[k]) - osL[k]);
                osR[k] = osR[k] + clipBlend * (softClipSample(osR[k]) - osR[k]);
            }
            truePeakL = std::max(truePeakL, std::abs(osL[k]));
            truePeakR = std::max(truePeakR, std::abs(osR[k]));
        }

        const float clippedL = oversamplerL.downsample4x(osL);
        const float clippedR = oversamplerR.downsample4x(osR);

        // Stereo-linked vs unlinked True-Peak detector
        const float maxTp = std::max(truePeakL, truePeakR);
        const float detL = truePeakL + stereoLink * (maxTp - truePeakL);
        const float detR = truePeakR + stereoLink * (maxTp - truePeakR);

        const float reqGainL = (detL > ceilLin) ? (ceilLin / detL) : 1.0f;
        const float reqGainR = (detR > ceilLin) ? (ceilLin / detR) : 1.0f;

        const float effRelMs = autoRelease.computeEffectiveReleaseMs(maxTp, releaseMs, autoBlend);
        const float relCoeff = std::exp(-1.0f / (std::max(0.002f, effRelMs * 0.001f) * srF));

        grEnvL = (reqGainL < grEnvL) ? (reqGainL + atkCoeff * (grEnvL - reqGainL))
                                     : (reqGainL + relCoeff * (grEnvL - reqGainL));
        grEnvR = (reqGainR < grEnvR) ? (reqGainR + atkCoeff * (grEnvR - reqGainR))
                                     : (reqGainR + relCoeff * (grEnvR - reqGainR));

        // Lookahead audio aligns with detector envelope, followed by brickwall ceiling clamp
        float delL = 0.0f, delR = 0.0f;
        lookahead.process(clippedL, clippedR, delL, delR);

        const float wetL = std::clamp(delL * grEnvL, -ceilLin, ceilLin);
        const float wetR = std::clamp(delR * grEnvR, -ceilLin, ceilLin);

        // Phase-aligned parallel dry/wet blend against lookahead-aligned signal
        const float mix = smoothMix.getNextValue();
        chL[i] = delL + mix * (wetL - delL);
        chR[i] = delR + mix * (wetR - delR);

        blockEnvPeak = std::max(blockEnvPeak, std::max(std::abs(chL[i]), std::abs(chR[i])));
        const float instGrDb = SingleSuite::gainToDb(std::min(grEnvL, grEnvR));
        if (instGrDb < maxGrDb)
            maxGrDb = instGrDb;
    }

    envFIFO.push(blockEnvPeak);
    grFIFO.push(maxGrDb);
}

void RedtailsLimiterAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    macroController.saveOverrideMask(*xml);
    copyXmlToBinary(*xml, destData);
}

void RedtailsLimiterAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType())) {
        macroController.setInternalWrite(true);
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        macroController.loadOverrideMask(*xml, apvts.getRawParameterValue("macro")->load());
        macroController.setInternalWrite(false);
    }
}

juce::AudioProcessorEditor* RedtailsLimiterAudioProcessor::createEditor() {
    return new RedtailsLimiterAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsLimiterAudioProcessor();
}
