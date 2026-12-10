#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeCompressorTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS COMPRESSOR";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  \xE2\x80\xA2  HYBRID VCA / OPTO COMPRESSOR";
    t.accentColor    = juce::Colour(0xffec4899); // Magenta Rose
    t.accentGlow     = juce::Colour(0xfff472b6);
    t.chassisTop     = juce::Colour(0xff1e171d);
    t.chassisBottom  = juce::Colour(0xff130e13);
    t.endcheekBase   = juce::Colour(0xff27272a); // Carbon Weave
    t.endcheekStyle  = SingleSuite::EndcheekStyle::CarbonWeave;
    return t;
}
} // namespace

RedtailsCompressorAudioProcessorEditor::RedtailsCompressorAudioProcessorEditor(RedtailsCompressorAudioProcessor& p)
    : MacroDrawerEditor(p,
                        makeCompressorTheme(),
                        "COMPRESSION CHARACTER",
                        "VELVET LEVELER",
                        "PUNCHY GLUE",
                        false)
{
}
