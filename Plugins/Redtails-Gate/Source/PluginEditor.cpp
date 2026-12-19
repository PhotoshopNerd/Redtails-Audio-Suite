#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeGateTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS GATE";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  \xE2\x80\xA2  LOOKAHEAD HYSTERESIS GATE";
    t.accentColor    = juce::Colour(0xff38bdf8); // Frost Teal
    t.accentGlow     = juce::Colour(0xff7dd3fc);
    t.chassisTop     = juce::Colour(0xff161e27);
    t.chassisBottom  = juce::Colour(0xff0e1319);
    t.endcheekBase   = juce::Colour(0xff64748b); // Brushed Aluminum
    t.endcheekStyle  = SingleSuite::EndcheekStyle::BrushedAluminum;
    return t;
}
} // namespace

RedtailsGateAudioProcessorEditor::RedtailsGateAudioProcessorEditor(RedtailsGateAudioProcessor& p)
    : MacroDrawerEditor(p,
                        makeGateTheme(),
                        "GATE CONTOUR",
                        "GENTLE CLEANUP",
                        "TIGHT STACCATO",
                        false,
                        false)
{
}
