#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeTransientTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS TRANSIENT";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  \xE2\x80\xA2  DIFFERENTIAL TRANSIENT SHAPER";
    t.accentColor    = juce::Colour(0xff84cc16); // Lime Volt
    t.accentGlow     = juce::Colour(0xffa3e635);
    t.chassisTop     = juce::Colour(0xff181e16);
    t.chassisBottom  = juce::Colour(0xff0f140e);
    t.endcheekBase   = juce::Colour(0xff334155); // Anodized Slate
    t.endcheekStyle  = SingleSuite::EndcheekStyle::AnodizedSlate;
    return t;
}
} // namespace

RedtailsTransientAudioProcessorEditor::RedtailsTransientAudioProcessorEditor(RedtailsTransientAudioProcessor& p)
    : MacroDrawerEditor(p,
                        makeTransientTheme(),
                        "TRANSIENT IMPACT",
                        "TIGHT & DRY",
                        "EXPLOSIVE SMACK",
                        true)
{
}
