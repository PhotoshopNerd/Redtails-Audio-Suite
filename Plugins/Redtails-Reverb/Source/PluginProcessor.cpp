#include "PluginProcessor.h"
#include "PluginEditor.h"

SingleSuite::MacroController<RedtailsReverbAudioProcessor::kNumMacroTargets>::SpecArray
RedtailsReverbAudioProcessor::createMacroSpecs() {
    return {{
        { "preDelay",  "PRE-DELAY", " ms",     4.0f,    45.0f,  1.85f },
        { "decay",     "DECAY",     " s",      0.35f,    9.50f, 2.35f },
        { "size",      "SIZE",      "x",       0.45f,    1.85f, 1.00f },
        { "diffusion", "DIFFUSION", "",        0.45f,    0.95f, 0.72f },
        { "damping",   "DAMPING",   " Hz", 16000.0f,  1400.0f, 0.42f },
        { "bassDamp",  "BASS DAMP", "",        0.40f,    0.00f, 1.00f },
        { "modRate",   "MOD RATE",  " Hz",     0.95f,    0.45f, 1.00f },
        { "modDepth",  "MOD DEPTH", "",        0.08f,    0.65f, 1.15f },
        { "lowCut",    "LOW CUT",   " Hz",   180.0f,    35.0f, 0.55f },
        { "highCut",   "HIGH CUT",  " Hz", 18000.0f,  3200.0f, 0.52f }
    }};
}

RedtailsReverbAudioProcessor::RedtailsReverbAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout()),
      macroController(createMacroSpecs(), "macro")
{
    macroController.initializeAndAttach(apvts);

    midiMapper.bindCC(1,  "macro");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "preDelay");
    midiMapper.bindCC(21, "decay");
    midiMapper.bindCC(22, "size");
    midiMapper.bindCC(23, "diffusion");
    midiMapper.bindCC(24, "damping");
    midiMapper.bindCC(25, "bassDamp");
    midiMapper.bindCC(26, "modRate");
    midiMapper.bindCC(27, "modDepth");
    midiMapper.bindCC(28, "lowCut");
    midiMapper.bindCC(29, "highCut");
}

RedtailsReverbAudioProcessor::~RedtailsReverbAudioProcessor() {
    macroController.detach(apvts);
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsReverbAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Primary Macro & Dry/Wet Mix
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "macro", "Small & Bright -> Large & Dark",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Dry / Wet Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));

    // Slide-out Edit Drawer State
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "drawerOpen", "Edit Drawer", false));

    // 10 Coupled 8x8 FDN & Filter Parameters
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "preDelay", "Pre-Delay", juce::NormalisableRange<float>(0.0f, 250.0f, 0.1f, 0.5f), 10.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "decay", "Decay", juce::NormalisableRange<float>(0.15f, 20.0f, 0.01f, 0.4f), 1.15f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "size", "Size", juce::NormalisableRange<float>(0.4f, 2.0f, 0.01f), 0.94f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "diffusion", "Diffusion", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.68f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "damping", "Damping", juce::NormalisableRange<float>(500.0f, 18000.0f, 1.0f, 0.35f), 6600.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "bassDamp", "Bass Damp", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.26f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "modRate", "Mod Rate", juce::NormalisableRange<float>(0.05f, 4.0f, 0.01f, 0.5f), 0.77f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "modDepth", "Mod Depth", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.25f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "lowCut", "Low Cut", juce::NormalisableRange<float>(20.0f, 1000.0f, 1.0f, 0.4f), 98.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "highCut", "High Cut", juce::NormalisableRange<float>(1000.0f, 20000.0f, 1.0f, 0.4f), 9400.0f));

    return { params.begin(), params.end() };
}

bool RedtailsReverbAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo())
        return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void RedtailsReverbAudioProcessor::prepareToPlay(double sampleRate, int) {
    currentSampleRate = sampleRate;
    preDelayL.prepare(static_cast<int>(sampleRate * 0.30));
    preDelayR.prepare(static_cast<int>(sampleRate * 0.30));

    const float initPreSamp = apvts.getRawParameterValue("preDelay")->load() * 0.001f * static_cast<float>(sampleRate);
    preDelayTapL.prepare(sampleRate, 35.0f);
    preDelayTapR.prepare(sampleRate, 35.0f);
    preDelayTapL.reset(initPreSamp);
    preDelayTapR.reset(initPreSamp);

    fdnEngine.prepare(sampleRate);

    smoothMix.reset(sampleRate, 0.020);
    smoothMix.setCurrentAndTargetValue(apvts.getRawParameterValue("mix")->load());

    hpL = hpR = lpL = lpR = 0.0f;
}

void RedtailsReverbAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty()) {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numSamples = buffer.getNumSamples();
    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    for (int ch = 2; ch < numOut; ++ch)
        buffer.clear(ch, 0, numSamples);

    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const bool freeze = midiMapper.isSustainActive();

    ReverbParams p;
    p.engine    = 0;
    p.subMode   = 1; // Chamber base scale (0.85x) so Size 0.45x..1.85x covers tight room to huge hall
    p.era       = 2; // Clean Modern 24-bit colorless path
    p.preDelay  = apvts.getRawParameterValue("preDelay")->load();
    p.decay     = freeze ? 20.0f : apvts.getRawParameterValue("decay")->load();
    p.size      = apvts.getRawParameterValue("size")->load();
    p.diffusion = apvts.getRawParameterValue("diffusion")->load();
    p.damping   = apvts.getRawParameterValue("damping")->load();
    p.bassDamp  = apvts.getRawParameterValue("bassDamp")->load();
    p.modRate   = apvts.getRawParameterValue("modRate")->load();
    p.modDepth  = apvts.getRawParameterValue("modDepth")->load();

    fdnEngine.updateBlock(p);

    const float lowCut  = apvts.getRawParameterValue("lowCut")->load();
    const float highCut = apvts.getRawParameterValue("highCut")->load();
    const float srF     = static_cast<float>(currentSampleRate);

    const float targetPreSamp = p.preDelay * 0.001f * srF;
    preDelayTapL.setTarget(targetPreSamp);
    preDelayTapR.setTarget(targetPreSamp);

    smoothMix.setTargetValue(apvts.getRawParameterValue("mix")->load());

    const float hpCoeff    = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * lowCut / srF);
    const float lpCoeff    = std::exp(-juce::MathConstants<float>::twoPi * highCut / srF);
    const float oneMinusLp = 1.0f - lpCoeff;

    float* chL = buffer.getWritePointer(0);
    float* chR = buffer.getWritePointer(1);
    float wetPeak = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        const float dryL = chL[i];
        const float dryR = (numIn > 1) ? chR[i] : dryL;

        preDelayL.push(dryL);
        preDelayR.push(dryR);
        const float inL = preDelayTapL.read(preDelayL);
        const float inR = preDelayTapR.read(preDelayR);

        float wetL = 0.0f, wetR = 0.0f;
        fdnEngine.processSample(inL, inR, wetL, wetR);

        // Wet Low-Cut & High-Cut
        hpL += hpCoeff * (wetL - hpL);
        hpR += hpCoeff * (wetR - hpR);
        wetL -= hpL;
        wetR -= hpR;

        lpL = wetL * oneMinusLp + lpL * lpCoeff;
        lpR = wetR * oneMinusLp + lpR * lpCoeff;
        wetL = lpL;
        wetR = lpR;

        wetPeak = std::max(wetPeak, std::max(std::abs(wetL), std::abs(wetR)));

        const float m = smoothMix.getNextValue();
        const float dryGain = std::cos(m * juce::MathConstants<float>::halfPi);
        const float wetGain = std::sin(m * juce::MathConstants<float>::halfPi);

        chL[i] = dryL * dryGain + wetL * wetGain;
        chR[i] = dryR * dryGain + wetR * wetGain;
    }

    wetFIFO.push(wetPeak);
}

void RedtailsReverbAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    macroController.saveOverrideMask(*xml);
    copyXmlToBinary(*xml, destData);
}

void RedtailsReverbAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType())) {
        macroController.setInternalWrite(true);
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        macroController.loadOverrideMask(*xml, apvts.getRawParameterValue("macro")->load());
        macroController.setInternalWrite(false);
    }
}

juce::AudioProcessorEditor* RedtailsReverbAudioProcessor::createEditor() {
    return new RedtailsReverbAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsReverbAudioProcessor();
}
