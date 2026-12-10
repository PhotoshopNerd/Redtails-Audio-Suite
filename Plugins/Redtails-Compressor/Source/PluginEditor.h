#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/MacroDrawerEditor.h"

class RedtailsCompressorAudioProcessorEditor
    : public SingleSuite::MacroDrawerEditor<RedtailsCompressorAudioProcessor, RedtailsCompressorAudioProcessor::kNumMacroTargets> {
public:
    explicit RedtailsCompressorAudioProcessorEditor(RedtailsCompressorAudioProcessor& p);
    ~RedtailsCompressorAudioProcessorEditor() override = default;
};
