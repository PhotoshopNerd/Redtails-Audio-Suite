#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace SingleSuite {

struct MacroTargetSpec {
    const char* paramID;
    const char* displayName;
    const char* suffix;
    float startVal;
    float endVal;
    float curveExponent;
};

template <size_t NumTargets>
class MacroController : private juce::AudioProcessorValueTreeState::Listener {
public:
    using SpecArray = std::array<MacroTargetSpec, NumTargets>;

    explicit MacroController(const SpecArray& targetSpecs, juce::String macroID = "macro")
        : specs(targetSpecs), macroParamID(std::move(macroID))
    {
        for (auto& flag : overridden)
            flag.store(false, std::memory_order_relaxed);
    }

    ~MacroController() override = default;

    const SpecArray& getSpecs() const noexcept { return specs; }

    float computeTargetValue(size_t idx, float macroT) const noexcept {
        const auto& s = specs[std::min(idx, NumTargets - 1)];
        const float t = std::clamp(macroT, 0.0f, 1.0f);
        const float shaped = std::pow(t, s.curveExponent);
        return s.startVal + (s.endVal - s.startVal) * shaped;
    }

    void initializeAndAttach(juce::AudioProcessorValueTreeState& apvts) {
        attachedState = &apvts;
        const float initMacro = apvts.getRawParameterValue(macroParamID)->load();
        lastMacroValue.store(initMacro, std::memory_order_relaxed);

        ScopedInternalWrite guard;
        for (size_t i = 0; i < NumTargets; ++i) {
            overridden[i].store(false, std::memory_order_relaxed);
            if (auto* param = apvts.getParameter(specs[i].paramID)) {
                const float val = computeTargetValue(i, initMacro);
                param->setValueNotifyingHost(param->convertTo0to1(val));
            }
        }

        apvts.addParameterListener(macroParamID, this);
        for (size_t i = 0; i < NumTargets; ++i)
            apvts.addParameterListener(specs[i].paramID, this);
    }

    void detach(juce::AudioProcessorValueTreeState& apvts) {
        apvts.removeParameterListener(macroParamID, this);
        for (size_t i = 0; i < NumTargets; ++i)
            apvts.removeParameterListener(specs[i].paramID, this);
        attachedState = nullptr;
    }

    bool isOverridden(size_t idx) const noexcept {
        if (idx >= NumTargets)
            return false;
        return overridden[idx].load(std::memory_order_relaxed);
    }

    bool hasAnyOverride() const noexcept {
        for (size_t i = 0; i < NumTargets; ++i) {
            if (overridden[i].load(std::memory_order_relaxed))
                return true;
        }
        return false;
    }

    void resetAllToMacro() {
        if (attachedState == nullptr)
            return;

        const float macroVal = attachedState->getRawParameterValue(macroParamID)->load();
        ScopedInternalWrite guard;
        for (size_t i = 0; i < NumTargets; ++i) {
            overridden[i].store(false, std::memory_order_relaxed);
            if (auto* param = attachedState->getParameter(specs[i].paramID)) {
                const float val = computeTargetValue(i, macroVal);
                param->setValueNotifyingHost(param->convertTo0to1(val));
            }
        }
    }

    void saveOverrideMask(juce::XmlElement& xml) const {
        juce::String mask;
        for (size_t i = 0; i < NumTargets; ++i)
            mask += overridden[i].load(std::memory_order_relaxed) ? "1" : "0";
        xml.setAttribute("overrideMask", mask);
    }

    void loadOverrideMask(const juce::XmlElement& xml, float restoredMacroVal) {
        lastMacroValue.store(restoredMacroVal, std::memory_order_relaxed);
        const auto mask = xml.getStringAttribute("overrideMask", {});
        for (size_t i = 0; i < NumTargets; ++i) {
            const bool ov = (static_cast<int>(i) < mask.length() && mask[static_cast<int>(i)] == '1');
            overridden[i].store(ov, std::memory_order_relaxed);
        }
    }

    void setInternalWrite(bool flag) noexcept {
        auto& depth = threadInternalWriteDepth();
        if (flag)
            ++depth;
        else if (depth > 0)
            --depth;
    }

private:
    static int& threadInternalWriteDepth() noexcept {
        thread_local int depth = 0;
        return depth;
    }

    struct ScopedInternalWrite {
        ScopedInternalWrite() noexcept { ++threadInternalWriteDepth(); }
        ~ScopedInternalWrite() noexcept {
            auto& d = threadInternalWriteDepth();
            if (d > 0) --d;
        }
    };

    void parameterChanged(const juce::String& parameterID, float newValue) override {
        if (parameterID == macroParamID) {
            const float prev = lastMacroValue.exchange(newValue, std::memory_order_relaxed);
            if (threadInternalWriteDepth() == 0)
                handleMacroSweep(prev, newValue);
            return;
        }

        if (threadInternalWriteDepth() > 0)
            return;

        for (size_t i = 0; i < NumTargets; ++i) {
            if (parameterID == specs[i].paramID) {
                overridden[i].store(true, std::memory_order_relaxed);
                break;
            }
        }
    }

    void handleMacroSweep(float prevMacro, float newMacro) {
        if (attachedState == nullptr)
            return;

        ScopedInternalWrite guard;

        for (size_t i = 0; i < NumTargets; ++i) {
            auto* param = attachedState->getParameter(specs[i].paramID);
            if (param == nullptr)
                continue;

            const float prevCurveVal = computeTargetValue(i, prevMacro);
            const float newCurveVal  = computeTargetValue(i, newMacro);
            const float normNew      = param->convertTo0to1(newCurveVal);
            const float curActual    = attachedState->getRawParameterValue(specs[i].paramID)->load();
            const float normCur      = param->convertTo0to1(curActual);

            if (overridden[i].load(std::memory_order_relaxed)) {
                const float normPrev = param->convertTo0to1(prevCurveVal);

                constexpr float kPickupTolerance = 0.020f;
                const bool crossed = ((normPrev <= normCur && normNew >= normCur) ||
                                      (normPrev >= normCur && normNew <= normCur));
                const bool withinTol = std::abs(normNew - normCur) <= kPickupTolerance;

                if (crossed || withinTol) {
                    overridden[i].store(false, std::memory_order_relaxed);
                    if (std::abs(normNew - normCur) > 1.0e-6f)
                        param->setValueNotifyingHost(normNew);
                }
            } else if (std::abs(normNew - normCur) > 1.0e-6f) {
                param->setValueNotifyingHost(normNew);
            }
        }
    }

    SpecArray specs;
    juce::String macroParamID;
    juce::AudioProcessorValueTreeState* attachedState = nullptr;
    std::array<std::atomic<bool>, NumTargets> overridden{};
    std::atomic<float> lastMacroValue{ 0.35f };
};

} // namespace SingleSuite
