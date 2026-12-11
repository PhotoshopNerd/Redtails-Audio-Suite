#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

RedtailsRotaryProcessor::RedtailsRotaryProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "RedtailsRotaryState", createParameterLayout())
{
    speedParam     = apvts.getRawParameterValue("speed");
    hornDrumParam  = apvts.getRawParameterValue("horn_drum");
    mixParam       = apvts.getRawParameterValue("mix");
    brakeRampParam = apvts.getRawParameterValue("brake_ramp");
    tubeDriveParam = apvts.getRawParameterValue("tube_drive");
    micSpreadParam = apvts.getRawParameterValue("mic_spread");
    crossoverParam = apvts.getRawParameterValue("crossover");

    // Classic MIDI bindings: CC 1 (Mod Wheel) -> Rotor Speed, CC 11 -> Mix
    midiCCMapper.bindCC(1, "speed");
    midiCCMapper.bindCC(11, "mix");

    for (size_t i = 0; i < kScopePoints; ++i)
    {
        hornRing[i].store(0.5f, std::memory_order_relaxed);
        drumRing[i].store(0.5f, std::memory_order_relaxed);
        beatRing[i].store(0.5f, std::memory_order_relaxed);
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout
RedtailsRotaryProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Primary 3 Knobs
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "speed", 1 },
        "Speed",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f),
        0.20f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "horn_drum", 1 },
        "Horn / Drum",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.5f),
        10.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "mix", 1 },
        "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    // Slide-Out Drawer Controls
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "brake_ramp", 1 },
        "Brake / Ramp",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f),
        45.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "tube_drive", 1 },
        "Tube Drive",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f),
        22.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "mic_spread", 1 },
        "Mic Spread",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f),
        75.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "crossover", 1 },
        "Crossover",
        juce::NormalisableRange<float>(400.0f, 1200.0f, 1.0f, 0.65f),
        800.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));

    return { params.begin(), params.end() };
}

void RedtailsRotaryProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = std::max(8000.0, sampleRate);

    const float initCrossover = crossoverParam->load();
    for (size_t ch = 0; ch < 2; ++ch)
    {
        preampTubes[ch].prepare(currentSampleRate);
        preampDcBlockers[ch].prepare(currentSampleRate);
        preampDcBlockers[ch].setCutoff(10.0f);

        drumCrossoverLP1[ch].prepare(currentSampleRate);
        drumCrossoverLP2[ch].prepare(currentSampleRate);
        hornCrossoverHP1[ch].prepare(currentSampleRate);
        hornCrossoverHP2[ch].prepare(currentSampleRate);

        drumCrossoverLP1[ch].setCutoff(initCrossover);
        drumCrossoverLP2[ch].setCutoff(initCrossover);
        hornCrossoverHP1[ch].setCutoff(initCrossover);
        hornCrossoverHP2[ch].setCutoff(initCrossover);

        hornAirShadeLP[ch].prepare(currentSampleRate);
        hornAirShadeLP[ch].setCutoff(12000.0f);

        hornDopplerDelays[ch].prepare(currentSampleRate, 30.0f);
        drumDopplerDelays[ch].prepare(currentSampleRate, 30.0f);
        hornDopplerDelays[ch].reset();
        drumDopplerDelays[ch].reset();
    }

    hornLfo.prepare(currentSampleRate);
    drumLfo.prepare(currentSampleRate);

    const float initSpeed = speedParam->load();
    hornCurrentFreqHz = 0.75 + static_cast<double>(initSpeed) * (6.80 - 0.75);
    drumCurrentFreqHz = 0.65 + static_cast<double>(initSpeed) * (5.70 - 0.65);

    constexpr double rampSeconds = 0.02;
    smoothSpeedMorph.reset(currentSampleRate, rampSeconds);
    smoothHornDrum.reset(currentSampleRate, rampSeconds);
    smoothMix.reset(currentSampleRate, rampSeconds);
    smoothBrakeRamp.reset(currentSampleRate, rampSeconds);
    smoothTubeDrive.reset(currentSampleRate, rampSeconds);
    smoothMicSpread.reset(currentSampleRate, rampSeconds);
    smoothCrossoverHz.reset(currentSampleRate, rampSeconds);

    scopeDecimationPeriod  = std::max(64, static_cast<int>(currentSampleRate / 60.0));
    scopeDecimationCounter = 0;
}

void RedtailsRotaryProcessor::releaseResources()
{
    for (size_t ch = 0; ch < 2; ++ch)
    {
        hornDopplerDelays[ch].reset();
        drumDopplerDelays[ch].reset();
    }
}

bool RedtailsRotaryProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainIn.isDisabled() || mainOut.isDisabled())
        return false;

    return (mainIn == mainOut) && (mainIn == juce::AudioChannelSet::mono()
                                || mainIn == juce::AudioChannelSet::stereo());
}

void RedtailsRotaryProcessor::pushScopePoint(float hornMod, float drumMod, float combinedBeat) noexcept
{
    const int writeIdx = ringWriteIndex.load(std::memory_order_relaxed);
    const size_t slot  = static_cast<size_t>(writeIdx % kScopePoints);

    hornRing[slot].store(std::clamp(hornMod, 0.0f, 1.0f), std::memory_order_relaxed);
    drumRing[slot].store(std::clamp(drumMod, 0.0f, 1.0f), std::memory_order_relaxed);
    beatRing[slot].store(std::clamp(combinedBeat, 0.0f, 1.0f), std::memory_order_relaxed);

    ringWriteIndex.store((writeIdx + 1) % kScopePoints, std::memory_order_release);
}

void RedtailsRotaryProcessor::copyScopeHistory(std::array<float, kScopePoints>& hornOut,
                                               std::array<float, kScopePoints>& drumOut,
                                               std::array<float, kScopePoints>& beatOut) const noexcept
{
    const int head = ringWriteIndex.load(std::memory_order_acquire);
    for (int i = 0; i < kScopePoints; ++i)
    {
        const size_t idx = static_cast<size_t>((head + i) % kScopePoints);
        hornOut[static_cast<size_t>(i)] = hornRing[idx].load(std::memory_order_relaxed);
        drumOut[static_cast<size_t>(i)] = drumRing[idx].load(std::memory_order_relaxed);
        beatOut[static_cast<size_t>(i)] = beatRing[idx].load(std::memory_order_relaxed);
    }
}

void RedtailsRotaryProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = std::min(2, buffer.getNumChannels());
    const int numSamples  = buffer.getNumSamples();
    if (numChannels == 0 || numSamples == 0)
        return;

    midiCCMapper.processMidiBuffer(midiMessages, apvts);

    smoothSpeedMorph.setTargetValue(speedParam->load());
    smoothHornDrum.setTargetValue(hornDrumParam->load() * 0.01f);
    smoothMix.setTargetValue(mixParam->load() * 0.01f);
    smoothBrakeRamp.setTargetValue(brakeRampParam->load() * 0.01f);
    smoothTubeDrive.setTargetValue(tubeDriveParam->load() * 0.01f);
    smoothMicSpread.setTargetValue(micSpreadParam->load() * 0.01f);
    smoothCrossoverHz.setTargetValue(crossoverParam->load());

    constexpr double twoPi = 6.28318530717958647692;
    const double invSampleRate = 1.0 / currentSampleRate;
    float lastCrossover = -1.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        const float speedMorph  = smoothSpeedMorph.getNextValue();
        const float hornDrumBal = smoothHornDrum.getNextValue();   // [-1.0 Drum .. +1.0 Horn]
        const float mix         = smoothMix.getNextValue();
        const float brakeRamp   = smoothBrakeRamp.getNextValue();  // [0.0 Brake .. 1.0 Heavy Inertia]
        const float tubeDrive   = smoothTubeDrive.getNextValue();
        const float micSpread   = smoothMicSpread.getNextValue();
        const float crossoverHz = smoothCrossoverHz.getNextValue();

        if (std::abs(crossoverHz - lastCrossover) > 0.25f)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const size_t c = static_cast<size_t>(ch);
                drumCrossoverLP1[c].setCutoff(crossoverHz);
                drumCrossoverLP2[c].setCutoff(crossoverHz);
                hornCrossoverHP1[c].setCutoff(crossoverHz);
                hornCrossoverHP2[c].setCutoff(crossoverHz);
            }
            lastCrossover = crossoverHz;
        }

        // 1. Rotor Speed Targets & Asymmetric Mechanical Inertia Ballistics
        const bool isBraked = (brakeRamp <= 0.025f);
        const double targetHornHz = isBraked ? 0.0 : (0.75 + static_cast<double>(speedMorph) * (6.80 - 0.75));
        const double targetDrumHz = isBraked ? 0.0 : (0.65 + static_cast<double>(speedMorph) * (5.70 - 0.65));

        const double inertiaScale = isBraked ? 0.35 : (0.30 + static_cast<double>(brakeRamp) * 1.45);
        const double hornTauSec   = (targetHornHz > hornCurrentFreqHz ? 0.75 : 1.05) * inertiaScale;
        const double drumTauSec   = (targetDrumHz > drumCurrentFreqHz ? 2.40 : 3.10) * inertiaScale;

        const double hornAlpha = 1.0 - std::exp(-invSampleRate / std::max(0.05, hornTauSec));
        const double drumAlpha = 1.0 - std::exp(-invSampleRate / std::max(0.05, drumTauSec));

        hornCurrentFreqHz += hornAlpha * (targetHornHz - hornCurrentFreqHz);
        drumCurrentFreqHz += drumAlpha * (targetDrumHz - drumCurrentFreqHz);

        // Advance shared QuadratureLFOs and quadrature phase angles (horn & drum counter-rotate)
        hornLfo.setFrequency(static_cast<float>(hornCurrentFreqHz));
        drumLfo.setFrequency(static_cast<float>(drumCurrentFreqHz));
        (void) hornLfo.processSample();
        (void) drumLfo.processSample();

        hornPhaseRad += twoPi * hornCurrentFreqHz * invSampleRate;
        drumPhaseRad -= twoPi * drumCurrentFreqHz * invSampleRate; // Counter-rotating bass drum
        if (hornPhaseRad >= twoPi) hornPhaseRad -= twoPi;
        if (drumPhaseRad < 0.0)    drumPhaseRad += twoPi;

        // Stereo mic azimuth offset: 0 rad (mono center) -> pi/2 rad (180 deg wide stereo pair)
        const double micHalfAngle = static_cast<double>(micSpread) * 1.5707963267948966;

        // Horn/Drum level & Doppler intensity scaling
        const float hornLevel     = juce::Decibels::decibelsToGain(hornDrumBal * 6.0f);
        const float drumLevel     = juce::Decibels::decibelsToGain(-hornDrumBal * 6.0f);
        const float dopplerFactor = 0.75f + 0.45f * std::abs(hornDrumBal);

        // Preamp tube drive gain + auto-level trim
        const float driveLin    = juce::Decibels::decibelsToGain(tubeDrive * 16.0f);
        const float driveTrim   = juce::Decibels::decibelsToGain(-tubeDrive * 9.5f);
        const float tubeBias    = tubeDrive * 0.16f;

        float scopeHornVal = 0.5f;
        float scopeDrumVal = 0.5f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const size_t c = static_cast<size_t>(ch);
            float* data = buffer.getWritePointer(ch);
            const float dry = data[n];

            // 2. Class-A Tube Preamp Stage
            float pre = dry;
            if (tubeDrive > 0.001f)
            {
                const float normOffset = preampTubes[c].processSample(tubeBias);
                const float saturated  = preampTubes[c].processSample(dry * driveLin + tubeBias) - normOffset;
                pre = preampDcBlockers[c].processSample(saturated) * driveTrim;
            }

            // 3. Crossover Split into Bass Drum & Treble Horn Bands
            const float drumBand = drumCrossoverLP2[c].processSample(drumCrossoverLP1[c].processSample(pre));
            const float hornBand = hornCrossoverHP2[c].processSample(hornCrossoverHP1[c].processSample(pre));

            // 4. Channel Microphone Angles (L = -micHalfAngle, R = +micHalfAngle)
            const double chAngleOffset = (ch == 0) ? -micHalfAngle : micHalfAngle;
            const double hAngle = hornPhaseRad + chAngleOffset;
            const double dAngle = drumPhaseRad - chAngleOffset;

            const float hCos = static_cast<float>(std::cos(hAngle)); // Front/back facing -> AM + air shade
            const float hSin = static_cast<float>(std::sin(hAngle)); // Velocity toward mic -> Doppler delay
            const float dCos = static_cast<float>(std::cos(dAngle));
            const float dSin = static_cast<float>(std::sin(dAngle));

            if (ch == 0)
            {
                scopeHornVal = 0.5f + 0.45f * hCos;
                scopeDrumVal = 0.5f + 0.45f * dCos;
            }

            // 5. Doppler Pitch Modulation via ModDelayLine
            const float hornDelayMs = 4.5f + hSin * (1.75f * dopplerFactor);
            const float drumDelayMs = 6.0f + dSin * (0.85f * dopplerFactor);

            const float hornDelayed = hornDopplerDelays[c].processSample(hornBand, hornDelayMs);
            const float drumDelayed = drumDopplerDelays[c].processSample(drumBand, drumDelayMs);

            // 6. Directional Horn Amplitude & High-Frequency Air Shading
            const float hornAmGain  = 0.72f + 0.28f * hCos;
            const float drumAmGain  = 0.80f + 0.20f * dCos;
            const float shadeCutoff = 3400.0f + std::max(0.0f, hCos) * 14500.0f;
            hornAirShadeLP[c].setCutoff(shadeCutoff);

            const float hornOut = hornAirShadeLP[c].processSample(hornDelayed) * hornAmGain * hornLevel;
            const float drumOut = drumDelayed * drumAmGain * drumLevel;

            const float wet = hornOut + drumOut;
            data[n] = dry + mix * (wet - dry);
        }

        if (++scopeDecimationCounter >= scopeDecimationPeriod)
        {
            const float combinedBeat = std::clamp(0.5f + 0.65f * ((scopeHornVal - 0.5f) * 0.65f + (scopeDrumVal - 0.5f) * 0.55f),
                                                  0.0f, 1.0f);
            pushScopePoint(scopeHornVal, scopeDrumVal, combinedBeat);
            scopeDecimationCounter = 0;
        }
    }

    currentHornHz.store(static_cast<float>(hornCurrentFreqHz), std::memory_order_relaxed);
    currentDrumHz.store(static_cast<float>(drumCurrentFreqHz), std::memory_order_relaxed);
    brakeEngaged.store(brakeRampParam->load() <= 2.5f, std::memory_order_relaxed);
}

void RedtailsRotaryProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsRotaryProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RedtailsRotaryProcessor();
}
