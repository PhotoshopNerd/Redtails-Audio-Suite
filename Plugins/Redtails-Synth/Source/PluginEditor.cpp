#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeSynthTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS SYNTH";
    t.pluginSubtitle = "HYBRID VIRTUAL ANALOG // STEP 1 ENGINE SCAFFOLD";
    t.accentColor    = juce::Colour(0xffe05a47);
    t.accentGlow     = juce::Colour(0x55e05a47);
    t.chassisTop     = juce::Colour(0xff1e222a);
    t.chassisBottom  = juce::Colour(0xff12151a);
    t.endcheekBase   = juce::Colour(0xff4a2c1d);
    t.endcheekStyle  = SingleSuite::EndcheekStyle::WalnutWood;
    return t;
}
} // namespace

RedtailsSynthAudioProcessorEditor::RedtailsSynthAudioProcessorEditor(RedtailsSynthAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      lookAndFeel(makeSynthTheme())
{
    setLookAndFeel(&lookAndFeel);

    configureKnob(masterGainSlider, masterGainLabel, "MASTER");
    configureKnob(chorusMixSlider,  chorusMixLabel,  "CHORUS MIX");
    configureKnob(chorusRateSlider, chorusRateLabel, "CHORUS RATE");
    configureKnob(delayMixSlider,   delayMixLabel,   "DELAY MIX");

    masterGainAtt = std::make_unique<Attachment>(audioProcessor.apvts, "masterGain", masterGainSlider);
    chorusMixAtt  = std::make_unique<Attachment>(audioProcessor.apvts, "chorusMix",  chorusMixSlider);
    chorusRateAtt = std::make_unique<Attachment>(audioProcessor.apvts, "chorusRate", chorusRateSlider);
    delayMixAtt   = std::make_unique<Attachment>(audioProcessor.apvts, "delayMix",   delayMixSlider);

    setSize(860, 420);
}

RedtailsSynthAudioProcessorEditor::~RedtailsSynthAudioProcessorEditor() {
    setLookAndFeel(nullptr);
}

void RedtailsSynthAudioProcessorEditor::configureKnob(juce::Slider& slider, juce::Label& label, const juce::String& text) {
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 18);
    addAndMakeVisible(slider);

    label.setText(text, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centred);
    label.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    addAndMakeVisible(label);
}

void RedtailsSynthAudioProcessorEditor::paint(juce::Graphics& g) {
    const auto& theme = lookAndFeel.getTheme();
    auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient bg(theme.chassisTop, 0.0f, 0.0f,
                            theme.chassisBottom, 0.0f, bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillRect(bounds);

    constexpr float cheekW = 28.0f;
    lookAndFeel.drawEndcheek(g, bounds.removeFromLeft(cheekW), true);
    lookAndFeel.drawEndcheek(g, bounds.removeFromRight(cheekW), false);

    auto header = bounds.reduced(24.0f, 18.0f).removeFromTop(54.0f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText(theme.pluginTitle, header.removeFromTop(28.0f), juce::Justification::centredLeft);

    g.setColour(theme.accentColor);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText(theme.pluginSubtitle, header, juce::Justification::centredLeft);
}

void RedtailsSynthAudioProcessorEditor::resized() {
    auto area = getLocalBounds().reduced(56, 96);
    const int colW = area.getWidth() / 4;

    auto place = [&](juce::Slider& s, juce::Label& l, int idx) {
        auto col = area.withX(area.getX() + idx * colW).withWidth(colW).reduced(14, 16);
        l.setBounds(col.removeFromTop(22));
        s.setBounds(col.reduced(8, 4));
    };

    place(masterGainSlider, masterGainLabel, 0);
    place(chorusMixSlider,  chorusMixLabel,  1);
    place(chorusRateSlider, chorusRateLabel, 2);
    place(delayMixSlider,   delayMixLabel,   3);
}
