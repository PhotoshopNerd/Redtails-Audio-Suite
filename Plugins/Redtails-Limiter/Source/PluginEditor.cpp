#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeLimiterTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS LIMITER";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  \xE2\x80\xA2  4X TRUE-PEAK MASTERING LIMITER";
    t.accentColor    = juce::Colour(0xfff97316); // Flame Orange
    t.accentGlow     = juce::Colour(0xfffb923c);
    t.chassisTop     = juce::Colour(0xff201915);
    t.chassisBottom  = juce::Colour(0xff140f0d);
    t.endcheekBase   = juce::Colour(0xff1e293b); // Tolex Leather
    t.endcheekStyle  = SingleSuite::EndcheekStyle::TolexLeather;
    return t;
}
} // namespace

RedtailsLimiterAudioProcessorEditor::RedtailsLimiterAudioProcessorEditor(RedtailsLimiterAudioProcessor& p)
    : MacroDrawerEditor(p,
                        makeLimiterTheme(),
                        "LIMITER INTENSITY",
                        "TRANSPARENT MASTER",
                        "LOUD & DENSE",
                        false,
                        false)
{
}
