#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/MacroDrawerEditor.h"

class RedtailsLimiterAudioProcessorEditor
    : public SingleSuite::MacroDrawerEditor<RedtailsLimiterAudioProcessor, RedtailsLimiterAudioProcessor::kNumMacroTargets> {
public:
    explicit RedtailsLimiterAudioProcessorEditor(RedtailsLimiterAudioProcessor& p);
    ~RedtailsLimiterAudioProcessorEditor() override = default;
};
