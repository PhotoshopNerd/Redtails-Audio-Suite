#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/MacroDrawerEditor.h"

class RedtailsSaturatorAudioProcessorEditor
    : public SingleSuite::MacroDrawerEditor<RedtailsSaturatorAudioProcessor,
                                            RedtailsSaturatorAudioProcessor::kNumMacroTargets>
{
public:
    explicit RedtailsSaturatorAudioProcessorEditor(RedtailsSaturatorAudioProcessor& p);
    ~RedtailsSaturatorAudioProcessorEditor() override = default;
};
