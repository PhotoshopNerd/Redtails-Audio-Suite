#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeExpanderTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS EXPANDER";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  \xE2\x80\xA2  DYNAMIC RANGE EXPANDER";
    t.accentColor    = juce::Colour(0xffeab308); // Solar Gold
    t.accentGlow     = juce::Colour(0xfffde047);
    t.chassisTop     = juce::Colour(0xff1f1c15);
    t.chassisBottom  = juce::Colour(0xff14120d);
    t.endcheekBase   = juce::Colour(0xff785a28); // Hammered Brass
    t.endcheekStyle  = SingleSuite::EndcheekStyle::HammeredBrass;
    return t;
}
} // namespace

RedtailsExpanderAudioProcessorEditor::RedtailsExpanderAudioProcessorEditor(RedtailsExpanderAudioProcessor& p)
    : MacroDrawerEditor(p,
                        makeExpanderTheme(),
                        "EXPANSION VOICING",
                        "NATURAL SILENCE",
                        "PUNCHY GROOVE",
                        false,
                        false)
{
}
