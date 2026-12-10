#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/MacroDrawerEditor.h"

class RedtailsGateAudioProcessorEditor
    : public SingleSuite::MacroDrawerEditor<RedtailsGateAudioProcessor, RedtailsGateAudioProcessor::kNumMacroTargets> {
public:
    explicit RedtailsGateAudioProcessorEditor(RedtailsGateAudioProcessor& p);
    ~RedtailsGateAudioProcessorEditor() override = default;
};
