#pragma once
#include <JuceHeader.h>

namespace SingleSuite {

enum class EndcheekStyle {
    WalnutWood,      // Warm vintage woodgrain
    BrushedAluminum, // Studio rack silver/titanium
    CarbonWeave,     // Modern dark carbon fiber
    TolexLeather,    // Classic amp pebbled leather
    HammeredBrass,   // Warm boutique bronze/brass
    AnodizedSlate    // Deep matte anodized metal
};

struct PluginTheme {
    juce::String pluginTitle;
    juce::String pluginSubtitle;
    juce::Colour accentColor;
    juce::Colour accentGlow;
    juce::Colour chassisTop;
    juce::Colour chassisBottom;
    juce::Colour endcheekBase;
    EndcheekStyle endcheekStyle = EndcheekStyle::WalnutWood;
};

} // namespace SingleSuite
