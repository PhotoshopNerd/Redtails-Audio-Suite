#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/MacroDrawerEditor.h"

class RedtailsTransientAudioProcessorEditor
    : public SingleSuite::MacroDrawerEditor<RedtailsTransientAudioProcessor, RedtailsTransientAudioProcessor::kNumMacroTargets> {
public:
    explicit RedtailsTransientAudioProcessorEditor(RedtailsTransientAudioProcessor& p);
    ~RedtailsTransientAudioProcessorEditor() override = default;
};
