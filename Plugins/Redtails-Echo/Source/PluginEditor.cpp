#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeEchoTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS ECHO";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  •  WARM TAPE ECHO";
    t.accentColor    = juce::Colour(0xffe07a5f); // Vintage Copper
    t.accentGlow     = juce::Colour(0xfff2a28c);
    t.chassisTop     = juce::Colour(0xff211b19);
    t.chassisBottom  = juce::Colour(0xff141110);
    t.endcheekBase   = juce::Colour(0xff6b3e26); // Rich Mahogany / Walnut
    t.endcheekStyle  = SingleSuite::EndcheekStyle::WalnutWood;
    return t;
}
} // namespace

RedtailsEchoAudioProcessorEditor::RedtailsEchoAudioProcessorEditor(RedtailsEchoAudioProcessor& p)
    : AudioProcessorEditor(&p),
      lookAndFeel(makeEchoTheme()),
      visualizer(p.getAudioFIFO(), p.getVizDelayMs(), p.getVizFeedback(), p.getVizPingPong(), makeEchoTheme().accentColor)
{
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(visualizer);

    auto setupKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& text, const juce::String& suffix) {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
        s.setTextValueSuffix(suffix);
        addAndMakeVisible(s);

        l.setText(text, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        l.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        addAndMakeVisible(l);
    };

    setupKnob(spaceSlider,   spaceLabel,   "SPACE",   " ms");
    setupKnob(repeatsSlider, repeatsLabel, "REPEATS", "");
    setupKnob(mixSlider,     mixLabel,     "MIX",     "");

    editButton.setClickingTogglesState(true);
    editButton.onClick = [this] { updateDrawerVisibility(); };
    addAndMakeVisible(editButton);

    setupKnob(ageSlider,     ageLabel,     "TAPE AGE", "");
    setupKnob(dampingSlider, dampingLabel, "DAMPING",  " Hz");
    setupKnob(duckingSlider, duckingLabel, "DUCKING",  "");

    spaceAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "spaceMs", spaceSlider);
    repAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "repeats", repeatsSlider);
    mixAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "mix", mixSlider);
    ageAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "tapeAge", ageSlider);
    dampAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "damping", dampingSlider);
    duckAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "ducking", duckingSlider);
    drawerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "drawerOpen", editButton);

    updateDrawerVisibility();
}

RedtailsEchoAudioProcessorEditor::~RedtailsEchoAudioProcessorEditor() {
    setLookAndFeel(nullptr);
}

void RedtailsEchoAudioProcessorEditor::updateDrawerVisibility() {
    const bool open = editButton.getToggleState();
    ageSlider.setVisible(open);
    ageLabel.setVisible(open);
    dampingSlider.setVisible(open);
    dampingLabel.setVisible(open);
    duckingSlider.setVisible(open);
    duckingLabel.setVisible(open);
    setSize(kWidth, open ? kExpandedHeight : kCollapsedHeight);
}

void RedtailsEchoAudioProcessorEditor::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    const auto& theme = lookAndFeel.getTheme();

    juce::ColourGradient chassis(theme.chassisTop, 0.0f, 0.0f, theme.chassisBottom, 0.0f, bounds.getBottom(), false);
    g.setGradientFill(chassis);
    g.fillRect(bounds);

    lookAndFeel.drawEndcheek(g, bounds.withWidth(static_cast<float>(kEndcheekWidth)), true);
    lookAndFeel.drawEndcheek(g, bounds.withTrimmedLeft(bounds.getWidth() - static_cast<float>(kEndcheekWidth)), false);

    auto headerArea = bounds.reduced(static_cast<float>(kEndcheekWidth + 16), 12.0f).removeFromTop(34.0f);
    g.setColour(juce::Colour(0xfff1f5f9));
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText(theme.pluginTitle, headerArea.removeFromTop(20.0f), juce::Justification::centredLeft);

    g.setColour(theme.accentColor.withAlpha(0.85f));
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawText(theme.pluginSubtitle, headerArea, juce::Justification::centredLeft);

    if (editButton.getToggleState()) {
        g.setColour(juce::Colour(0xff2c313d));
        g.drawHorizontalLine(kCollapsedHeight - 4, static_cast<float>(kEndcheekWidth + 14),
                             bounds.getWidth() - static_cast<float>(kEndcheekWidth + 14));
    }
}

void RedtailsEchoAudioProcessorEditor::resized() {
    auto inner = getLocalBounds().reduced(kEndcheekWidth + 14, 12);

    auto topBar = inner.removeFromTop(34);
    editButton.setBounds(topBar.removeFromRight(68).reduced(0, 4));

    inner.removeFromTop(8);
    visualizer.setBounds(inner.removeFromTop(82));
    inner.removeFromTop(14);

    auto knobRow = inner.removeFromTop(144);
    const int colW = knobRow.getWidth() / 3;

    auto layoutKnob = [](juce::Rectangle<int> cell, juce::Slider& s, juce::Label& l) {
        l.setBounds(cell.removeFromTop(18));
        s.setBounds(cell.reduced(6, 2));
    };

    layoutKnob(knobRow.removeFromLeft(colW), spaceSlider,   spaceLabel);
    layoutKnob(knobRow.removeFromLeft(colW), repeatsSlider, repeatsLabel);
    layoutKnob(knobRow,                      mixSlider,     mixLabel);

    if (editButton.getToggleState()) {
        inner.removeFromTop(16);
        auto drawerRow = inner.removeFromTop(96);
        const int dCol = drawerRow.getWidth() / 3;

        layoutKnob(drawerRow.removeFromLeft(dCol), ageSlider,     ageLabel);
        layoutKnob(drawerRow.removeFromLeft(dCol), dampingSlider, dampingLabel);
        layoutKnob(drawerRow,                      duckingSlider, duckingLabel);
    }
}
