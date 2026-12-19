#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeSaturatorTheme()
{
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS SATURATOR";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  \xE2\x80\xA2  4X TUBE & TAPE WAVESHAPER";
    t.accentColor    = juce::Colour(0xfff59e0b); // Warm Amber
    t.accentGlow     = juce::Colour(0xfffbbf24);
    t.chassisTop     = juce::Colour(0xff231d17);
    t.chassisBottom  = juce::Colour(0xff15110d);
    t.endcheekBase   = juce::Colour(0xff856129); // Hammered Brass
    t.endcheekStyle  = SingleSuite::EndcheekStyle::HammeredBrass;
    return t;
}
} // namespace

RedtailsSaturatorAudioProcessorEditor::RedtailsSaturatorAudioProcessorEditor(
    RedtailsSaturatorAudioProcessor& p)
    : MacroDrawerEditor(p,
                        makeSaturatorTheme(),
                        "SATURATION DRIVE",
                        "WARM CONSOLE",
                        "CRUSHED TUBE",
                        true /* bipolarVisualizer */)
{
}
