#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace {
struct Step1PlaceholderSound : public juce::SynthesiserSound {
    bool appliesToNote(int) override { return true; }
    bool appliesToChannel(int) override { return true; }
};

// Lightweight polyphonic verification voice for Step 1 (replaced by MIP-mapped Wavetable + ZDF engine in Steps 2-3)
class Step1PlaceholderVoice : public juce::SynthesiserVoice {
public:
    bool canPlaySound(juce::SynthesiserSound* s) override {
        return dynamic_cast<Step1PlaceholderSound*>(s) != nullptr;
    }

    void startNote(int midiNoteNumber, float velocity, juce::SynthesiserSound*, int) override {
        phaseA = 0.0;
        phaseB = 0.25;
        level = static_cast<double>(velocity) * 0.16;

        const double hz = juce::MidiMessage::getMidiNoteInHertz(midiNoteNumber);
        const double sr = getSampleRate();
        incA = (hz * 0.9975) / sr;
        incB = (hz * 1.0025) / sr;

        adsr.setSampleRate(sr);
        adsr.setParameters({ 0.012f, 0.30f, 0.72f, 0.40f });
        adsr.noteOn();
    }

    void stopNote(float, bool allowTailOff) override {
        if (allowTailOff) {
            adsr.noteOff();
        } else {
            clearCurrentNote();
            incA = incB = 0.0;
        }
    }

    void pitchWheelMoved(int) override {}
    void controllerMoved(int, int) override {}

    void renderNextBlock(juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples) override {
        if (incA == 0.0)
            return;

        while (--numSamples >= 0) {
            const float env = adsr.getNextSample();

            // Soft-limited dual detuned saw/sine blend
            const float sawA = static_cast<float>(2.0 * phaseA - 1.0);
            const float sawB = static_cast<float>(2.0 * phaseB - 1.0);
            const float sub  = static_cast<float>(std::sin(phaseA * juce::MathConstants<double>::twoPi));
            const float sample = std::tanh((0.35f * (sawA + sawB) + 0.45f * sub)) * static_cast<float>(level) * env;

            for (int ch = 0; ch < outputBuffer.getNumChannels(); ++ch)
                outputBuffer.addSample(ch, startSample, sample);

            phaseA += incA;
            if (phaseA >= 1.0) phaseA -= 1.0;
            phaseB += incB;
            if (phaseB >= 1.0) phaseB -= 1.0;

            ++startSample;

            if (!adsr.isActive()) {
                clearCurrentNote();
                incA = incB = 0.0;
                break;
            }
        }
    }

private:
    double phaseA = 0.0;
    double phaseB = 0.0;
    double incA = 0.0;
    double incB = 0.0;
    double level = 0.0;
    juce::ADSR adsr;
};
} // namespace

RedtailsSynthAudioProcessor::RedtailsSynthAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    constexpr int numVoices = 16;
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice(new Step1PlaceholderVoice());

    synth.addSound(new Step1PlaceholderSound());
}

juce::AudioProcessorValueTreeState::ParameterLayout RedtailsSynthAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "masterGain", "Master Gain", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.80f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "chorusMix", "Chorus Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.42f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "chorusRate", "Chorus Rate", juce::NormalisableRange<float>(0.05f, 5.0f, 0.01f, 0.45f), 0.65f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "delayMix", "Delay Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.25f));

    return { params.begin(), params.end() };
}

bool RedtailsSynthAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void RedtailsSynthAudioProcessor::prepareToPlay(double sampleRate, int) {
    synth.setCurrentPlaybackSampleRate(sampleRate);
    chorusEngine.prepare(sampleRate);

    SingleSuite::FX::DelayEngine::Parameters dInit;
    dInit.timeMs = 380.0f;
    dInit.feedback = 0.38f;
    dInit.mix = apvts.getRawParameterValue("delayMix")->load();
    dInit.pingPong = true;
    delayEngine.setParameters(dInit);
    delayEngine.prepare(sampleRate);
}

void RedtailsSynthAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    if (buffer.getNumChannels() < 2 || buffer.getNumSamples() == 0)
        return;

    synth.renderNextBlock(buffer, midiMessages, 0, buffer.getNumSamples());

    SingleSuite::FX::ChorusEngine::Parameters chorusParams;
    chorusParams.mix = apvts.getRawParameterValue("chorusMix")->load();
    chorusParams.rateHz = apvts.getRawParameterValue("chorusRate")->load();
    chorusParams.depth = 0.55f;
    chorusParams.fourVoices = true;
    chorusEngine.setParameters(chorusParams);
    chorusEngine.process(buffer, 2);

    SingleSuite::FX::DelayEngine::Parameters delayParams;
    delayParams.timeMs = 380.0f;
    delayParams.feedback = 0.38f;
    delayParams.mix = apvts.getRawParameterValue("delayMix")->load();
    delayParams.pingPong = true;
    delayEngine.setParameters(delayParams);
    delayEngine.process(buffer, 2);

    buffer.applyGain(apvts.getRawParameterValue("masterGain")->load());
}

void RedtailsSynthAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RedtailsSynthAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* RedtailsSynthAudioProcessor::createEditor() {
    return new RedtailsSynthAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new RedtailsSynthAudioProcessor();
}
