#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

namespace SingleSuite {

// Standardized MIDI CC mapper shared across the entire Redtails Audio Suite.
// Default convention:
//   CC 1  (Mod Wheel)   -> Primary Knob 1
//   CC 74 (Brightness)  -> Primary Knob 2
//   CC 91 (FX Send)     -> Wet/Dry Mix
//   CC 64 (Sustain)     -> Expressive Boost / Hold / Infinite Repeats
//   CC 20..27           -> Slide-out Edit Drawer Parameters
class MidiCCMapper {
public:
    void bindCC(int ccNumber, const juce::String& paramID) {
        if (ccNumber >= 0 && ccNumber < 128)
            ccToParam[static_cast<size_t>(ccNumber)] = paramID;
    }

    void processMidiBuffer(const juce::MidiBuffer& midiMessages,
                           juce::AudioProcessorValueTreeState& apvts) noexcept {
        for (const auto metadata : midiMessages) {
            const auto msg = metadata.getMessage();
            if (!msg.isController())
                continue;

            const int cc  = msg.getControllerNumber();
            const int val = msg.getControllerValue();

            if (cc == 64) {
                sustainActive.store(val >= 64, std::memory_order_relaxed);
                continue;
            }

            if (cc >= 0 && cc < 128) {
                const auto& paramID = ccToParam[static_cast<size_t>(cc)];
                if (paramID.isNotEmpty()) {
                    if (auto* param = apvts.getParameter(paramID)) {
                        const float normVal = juce::jlimit(0.0f, 1.0f, static_cast<float>(val) / 127.0f);
                        param->setValueNotifyingHost(normVal);
                    }
                }
            }
        }
    }

    bool isSustainActive() const noexcept {
        return sustainActive.load(std::memory_order_relaxed);
    }

private:
    std::array<juce::String, 128> ccToParam{};
    std::atomic<bool> sustainActive{ false };
};

} // namespace SingleSuite
