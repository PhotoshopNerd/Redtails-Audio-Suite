#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/MacroDrawerEditor.h"

class RedtailsExpanderAudioProcessorEditor
    : public SingleSuite::MacroDrawerEditor<RedtailsExpanderAudioProcessor, RedtailsExpanderAudioProcessor::kNumMacroTargets> {
public:
    explicit RedtailsExpanderAudioProcessorEditor(RedtailsExpanderAudioProcessor& p);
    ~RedtailsExpanderAudioProcessorEditor() override = default;
};
