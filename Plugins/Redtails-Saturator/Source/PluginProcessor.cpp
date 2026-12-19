#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

SingleSuite::MacroController<RedtailsSaturatorAudioProcessor::kNumMacroTargets>::SpecArray
RedtailsSaturatorAudioProcessor::createMacroSpecs()
{
    // Morphs smoothly from Warm Console (0.0) -> Crushed Tube (1.0)
    return {{
        { "drive_db",  "DRIVE",     " dB", 0.0f,     24.0f,   1.15f },
        { "even_bias", "EVEN BIAS", "",    0.12f,    0.88f,   1.25f },
        { "odd_clip",  "ODD CLIP",  "",    0.20f,    0.92f,   0.90f },
        { "pre_tilt",  "PRE-TILT",  " dB", 0.0f,     4.5f,    1.10f },
        { "low_bump",  "LOW BUMP",  " dB", 0.8f,     4.2f,    0.85f },
        { "high_damp", "HIGH DAMP", " Hz", 19500.0f, 6200.0f, 0.75f },
        { "output_db", "OUTPUT",    " dB", 0.0f,    -2.5f,    1.00f },
        { "auto_gain", "AUTO-GAIN", "",    0.90f,    0.85f,   1.00f }
    }};
}

juce::AudioProcessorValueTreeState::ParameterLayout
RedtailsSaturatorAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Primary 2 Knobs + Drawer state (matches SingleSuite::MacroDrawerEditor)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "macro", 1 }, "Saturation Drive",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.25f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "mix", 1 }, "Dry / Wet",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "drawerOpen", 1 }, "Edit Drawer", false));

    // 8 Slide-Out Drawer Targets
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "drive_db", 1 }, "Drive",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.05f), 6.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "even_bias", 1 }, "Even Bias",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.005f), 0.22f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "odd_clip", 1 }, "Odd Clip",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.005f), 0.30f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "pre_tilt", 1 }, "Pre-Tilt",
        juce::NormalisableRange<float>(-6.0f, 6.0f, 0.05f), 1.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "low_bump", 1 }, "Low Bump",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.05f), 1.2f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "high_damp", 1 }, "High Damp",
        juce::NormalisableRange<float>(2000.0f, 20000.0f, 1.0f, 0.35f), 16500.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "output_db", 1 }, "Output",
        juce::NormalisableRange<float>(-18.0f, 12.0f, 0.05f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "auto_gain", 1 }, "Auto-Gain",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.85f));

    return { params.begin(), params.end() };
}

RedtailsSaturatorAudioProcessor::RedtailsSaturatorAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout()),
      macroController(createMacroSpecs(), "macro")
{
    mixParam = apvts.getRawParameterValue("mix");

    const auto& specs = macroController.getSpecs();
    for (size_t i = 0; i < kNumMacroTargets; ++i)
        targetParams[i] = apvts.getRawParameterValue(specs[i].paramID);

    macroController.initializeAndAttach(apvts);

    // Standardized Redtails Audio Suite MIDI CC bindings
    midiMapper.bindCC(1,  "macro");
    midiMapper.bindCC(74, "high_damp");
    midiMapper.bindCC(91, "mix");
    midiMapper.bindCC(20, "drive_db");
    midiMapper.bindCC(21, "even_bias");
    midiMapper.bindCC(22, "odd_clip");
    midiMapper.bindCC(23, "pre_tilt");
    midiMapper.bindCC(24, "low_bump");
    midiMapper.bindCC(25, "high_damp");
    midiMapper.bindCC(26, "output_db");
    midiMapper.bindCC(27, "auto_gain");
}

RedtailsSaturatorAudioProcessor::~RedtailsSaturatorAudioProcessor()
{
    macroController.detach(apvts);
}

void RedtailsSaturatorAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = std::max(8000.0, sampleRate);
    const double oversampledRate = currentSampleRate * 4.0;

    for (size_t ch = 0; ch < 2; ++ch)
    {
        oversamplers[ch].reset();

        preTiltLP[ch].prepare(currentSampleRate);
        preTiltLP[ch].setCutoffHz(1000.0f);

        preTiltHP[ch].prepare(currentSampleRate);
        preTiltHP[ch].setCutoffHz(1000.0f);

        lowBumpLP[ch].prepare(currentSampleRate);
        lowBumpLP[ch].setCutoffHz(110.0f);

        lowBumpHP[ch].prepare(currentSampleRate);
        lowBumpHP[ch].setCutoffHz(42.0f);

        dcBlocker4x[ch].prepare(oversampledRate);
        dcBlocker4x[ch].setCutoffHz(10.0f);

        postHighDampLP[ch].prepare(currentSampleRate);
        postHighDampLP[ch].setCutoffHz(targetParams[kHighDamp]->load());
    }

    constexpr double rampSeconds = 0.02;
    smoothDriveDb.reset(currentSampleRate, rampSeconds);
    smoothEvenBias.reset(currentSampleRate, rampSeconds);
    smoothOddClip.reset(currentSampleRate, rampSeconds);
    smoothPreTiltDb.reset(currentSampleRate, rampSeconds);
    smoothLowBumpDb.reset(currentSampleRate, rampSeconds);
    smoothHighDampHz.reset(currentSampleRate, rampSeconds);
    smoothOutputDb.reset(currentSampleRate, rampSeconds);
    smoothAutoGain.reset(currentSampleRate, rampSeconds);
    smoothMix.reset(currentSampleRate, rampSeconds);

    smoothDriveDb.setCurrentAndTargetValue(targetParams[kDriveDb]->load());
    smoothEvenBias.setCurrentAndTargetValue(targetParams[kEvenBias]->load());
    smoothOddClip.setCurrentAndTargetValue(targetParams[kOddClip]->load());
    smoothPreTiltDb.setCurrentAndTargetValue(targetParams[kPreTilt]->load());
    smoothLowBumpDb.setCurrentAndTargetValue(targetParams[kLowBump]->load());
    smoothHighDampHz.setCurrentAndTargetValue(targetParams[kHighDamp]->load());
    smoothOutputDb.setCurrentAndTargetValue(targetParams[kOutputDb]->load());
    smoothAutoGain.setCurrentAndTargetValue(targetParams[kAutoGain]->load());
    smoothMix.setCurrentAndTargetValue(mixParam->load());

    setLatencySamples(0);
}

void RedtailsSaturatorAudioProcessor::releaseResources()
{
    for (size_t ch = 0; ch < 2; ++ch)
        oversamplers[ch].reset();
}

bool RedtailsSaturatorAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainIn.isDisabled() || mainOut.isDisabled())
        return false;

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    return mainIn == mainOut
        || (mainIn == juce::AudioChannelSet::mono() && mainOut == juce::AudioChannelSet::stereo());
}

float RedtailsSaturatorAudioProcessor::processWaveshaper4x(size_t ch,
                                                           float sample,
                                                           float driveLin,
                                                           float evenBias,
                                                           float oddClip) noexcept
{
    float up4[4];
    oversamplers[ch].upsample4x(sample, up4);

    // Stateless asymmetric Class-A triode curve + symmetric tape-clip blend at 4x rate
    const float biasOffset = evenBias * 0.42f;
    const float biasDc     = std::tanh(biasOffset);
    const float asymNorm   = 1.0f / std::max(0.25f, 1.0f - std::abs(biasDc));

    const float tapeDrive  = 1.0f + oddClip * 2.75f;
    const float tapeNorm   = 1.0f / std::tanh(tapeDrive);

    for (int i = 0; i < 4; ++i)
    {
        const float driven = up4[i] * driveLin;

        // Even-harmonic Class-A triode stage (DC-centered & normalized)
        const float evenStage = (std::tanh(driven + biasOffset) - biasDc) * asymNorm;

        // Odd-harmonic symmetric tape/transistor stage
        const float oddStage  = std::tanh(evenStage * tapeDrive) * tapeNorm;

        const float shaped = evenStage + oddClip * (oddStage - evenStage);
        up4[i] = dcBlocker4x[ch].process(shaped);
    }

    return oversamplers[ch].downsample4x(up4);
}

void RedtailsSaturatorAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                                   juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    if (!midiMessages.isEmpty())
    {
        midiMapper.processMidiBuffer(midiMessages, apvts);
        midiMessages.clear();
    }

    const int numOutChannels = std::min(2, buffer.getNumChannels());
    const int numInChannels  = getTotalNumInputChannels();
    const int numSamples     = buffer.getNumSamples();
    if (numOutChannels == 0 || numSamples == 0)
        return;

    // Optional expressive boost via CC 64 (Sustain pedal adds +3 dB drive)
    const float sustainBoostDb = midiMapper.isSustainActive() ? 3.0f : 0.0f;

    smoothDriveDb.setTargetValue(std::min(24.0f, targetParams[kDriveDb]->load() + sustainBoostDb));
    smoothEvenBias.setTargetValue(targetParams[kEvenBias]->load());
    smoothOddClip.setTargetValue(targetParams[kOddClip]->load());
    smoothPreTiltDb.setTargetValue(targetParams[kPreTilt]->load());
    smoothLowBumpDb.setTargetValue(targetParams[kLowBump]->load());
    smoothHighDampHz.setTargetValue(targetParams[kHighDamp]->load());
    smoothOutputDb.setTargetValue(targetParams[kOutputDb]->load());
    smoothAutoGain.setTargetValue(targetParams[kAutoGain]->load());
    smoothMix.setTargetValue(mixParam->load());

    if (!smoothHighDampHz.isSmoothing())
    {
        const float dampHz = smoothHighDampHz.getCurrentValue();
        for (int ch = 0; ch < numOutChannels; ++ch)
            postHighDampLP[static_cast<size_t>(ch)].setCutoffHz(dampHz);
    }

    float blockDryPeak = 0.0f;
    float blockWetPeak = 0.0f;

    float* ch0 = buffer.getWritePointer(0);
    float* ch1 = (numOutChannels > 1) ? buffer.getWritePointer(1) : nullptr;

    for (int n = 0; n < numSamples; ++n)
    {
        const float driveDb    = smoothDriveDb.getNextValue();
        const float evenBias   = smoothEvenBias.getNextValue();
        const float oddClip    = smoothOddClip.getNextValue();
        const float preTiltDb  = smoothPreTiltDb.getNextValue();
        const float lowBumpDb  = smoothLowBumpDb.getNextValue();
        const bool dampMoving  = smoothHighDampHz.isSmoothing();
        const float highDampHz = smoothHighDampHz.getNextValue();
        const float outputDb   = smoothOutputDb.getNextValue();
        const float autoGain   = smoothAutoGain.getNextValue();
        const float mix        = smoothMix.getNextValue();

        const float driveLin     = SingleSuite::dbToGain(driveDb);
        const float tiltHighGain = SingleSuite::dbToGain(preTiltDb * 0.5f);
        const float tiltLowGain  = SingleSuite::dbToGain(-preTiltDb * 0.5f);
        const float bumpGain     = SingleSuite::dbToGain(lowBumpDb) - 1.0f;

        // Compensate perceived loudness rise from drive + head-bump while preserving harmonic density
        const float autoCompDb   = -driveDb * 0.58f * autoGain - lowBumpDb * 0.22f * autoGain;
        const float postGainLin  = SingleSuite::dbToGain(outputDb + autoCompDb);

        const float rawIn[2] = {
            ch0[n],
            (numOutChannels > 1 && numInChannels > 1) ? ch1[n] : ch0[n]
        };

        for (int ch = 0; ch < numOutChannels; ++ch)
        {
            const size_t c = static_cast<size_t>(ch);
            const float dry = rawIn[c];

            // 1. Pre-Tilt EQ + Head-Bump warmth
            const float lowBand  = preTiltLP[c].process(dry);
            const float highBand = preTiltHP[c].process(dry);
            float preShaped = lowBand * tiltLowGain + highBand * tiltHighGain;

            const float headBump = lowBumpHP[c].process(lowBumpLP[c].process(preShaped));
            preShaped += headBump * bumpGain;

            // 2. 4x Oversampled Tube/Tape Waveshaper
            float wet = processWaveshaper4x(c, preShaped, driveLin, evenBias, oddClip);

            // 3. Post High-Damp 1-Pole Rolloff + Auto-Gain & Output Trim
            if (dampMoving)
                postHighDampLP[c].setCutoffHz(highDampHz);

            wet = postHighDampLP[c].process(wet) * postGainLin;

            // 4. Dry / Wet Blend
            const float outSample = dry + mix * (wet - dry);
            if (ch == 0)
                ch0[n] = outSample;
            else
                ch1[n] = outSample;

            blockDryPeak = std::max(blockDryPeak, std::abs(dry));
            blockWetPeak = std::max(blockWetPeak, std::abs(outSample));
        }
    }

    // Push envelope + bipolar harmonic/compression delta to SingleSuite visualizer
    envFIFO.push(std::clamp(blockWetPeak, 0.0f, 1.0f));
    const float deltaDb = (blockDryPeak > 1.0e-5f || blockWetPeak > 1.0e-5f)
        ? std::clamp(SingleSuite::gainToDb(blockWetPeak) - SingleSuite::gainToDb(blockDryPeak), -18.0f, 18.0f)
        : 0.0f;
    grFIFO.push(deltaDb);
}

void RedtailsSaturatorAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    macroController.saveOverrideMask(*xml);
    copyXmlToBinary(*xml, destData);
}

void RedtailsSaturatorAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        macroController.setInternalWrite(true);
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
        macroController.loadOverrideMask(*xmlState, apvts.getRawParameterValue("macro")->load());
        macroController.setInternalWrite(false);
    }
}

juce::AudioProcessorEditor* RedtailsSaturatorAudioProcessor::createEditor()
{
    return new RedtailsSaturatorAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RedtailsSaturatorAudioProcessor();
}
