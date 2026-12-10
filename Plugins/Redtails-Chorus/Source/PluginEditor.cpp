#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeChorusTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS CHORUS";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  •  MULTI-VOICE ENSEMBLE";
    t.accentColor    = juce::Colour(0xff3b82f6); // Cobalt Blue
    t.accentGlow     = juce::Colour(0xff60a5fa);
    t.chassisTop     = juce::Colour(0xff181d27);
    t.chassisBottom  = juce::Colour(0xff0f131b);
    t.endcheekBase   = juce::Colour(0xff334155); // Anodized Slate
    t.endcheekStyle  = SingleSuite::EndcheekStyle::AnodizedSlate;
    return t;
}
} // namespace

RedtailsChorusAudioProcessorEditor::RedtailsChorusAudioProcessorEditor(RedtailsChorusAudioProcessor& p)
    : AudioProcessorEditor(&p),
      lookAndFeel(makeChorusTheme()),
      visualizer(p.getAudioFIFO(), p.getModFIFO(), makeChorusTheme().accentColor)
{
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(visualizer);

    auto setupKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& text, const juce::String& suffix) {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
        s.setTextValueSuffix(suffix);
        addAndMakeVisible(s);

        l.setText(text, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        l.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        addAndMakeVisible(l);
    };

    setupKnob(depthSlider, depthLabel, "DEPTH", "");
    setupKnob(rateSlider,  rateLabel,  "RATE",  " Hz");
    setupKnob(mixSlider,   mixLabel,   "MIX",   "");

    editButton.setClickingTogglesState(true);
    editButton.onClick = [this] { updateDrawerVisibility(); };
    addAndMakeVisible(editButton);

    voicesBox.addItemList({ "2 Voices", "4 Voices" }, 1);
    addAndMakeVisible(voicesBox);
    voicesLabel.setText("VOICES", juce::dontSendNotification);
    voicesLabel.setJustificationType(juce::Justification::centred);
    voicesLabel.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    addAndMakeVisible(voicesLabel);

    setupKnob(spreadSlider, spreadLabel, "SPREAD", "");
    setupKnob(hpSlider,     hpLabel,     "HPF",    " Hz");
    setupKnob(toneSlider,   toneLabel,   "TONE",   " Hz");

    depthAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "depth", depthSlider);
    rateAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "rate", rateSlider);
    mixAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "mix", mixSlider);
    spreadAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "spread", spreadSlider);
    hpAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "highPass", hpSlider);
    toneAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "tone", toneSlider);
    voicesAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, "voices", voicesBox);
    drawerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "drawerOpen", editButton);

    updateDrawerVisibility();
}

RedtailsChorusAudioProcessorEditor::~RedtailsChorusAudioProcessorEditor() {
    setLookAndFeel(nullptr);
}

void RedtailsChorusAudioProcessorEditor::updateDrawerVisibility() {
    const bool open = editButton.getToggleState();
    voicesBox.setVisible(open);
    voicesLabel.setVisible(open);
    spreadSlider.setVisible(open);
    spreadLabel.setVisible(open);
    hpSlider.setVisible(open);
    hpLabel.setVisible(open);
    toneSlider.setVisible(open);
    toneLabel.setVisible(open);
    setSize(kWidth, open ? kExpandedHeight : kCollapsedHeight);
}

void RedtailsChorusAudioProcessorEditor::paint(juce::Graphics& g) {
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

void RedtailsChorusAudioProcessorEditor::resized() {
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
        s.setBounds(cell.reduced(4, 2));
    };

    layoutKnob(knobRow.removeFromLeft(colW), depthSlider, depthLabel);
    layoutKnob(knobRow.removeFromLeft(colW), rateSlider,  rateLabel);
    layoutKnob(knobRow,                      mixSlider,   mixLabel);

    if (editButton.getToggleState()) {
        inner.removeFromTop(16);
        auto drawerRow = inner.removeFromTop(96);
        const int dCol = drawerRow.getWidth() / 4;

        auto c1 = drawerRow.removeFromLeft(dCol);
        voicesLabel.setBounds(c1.removeFromTop(18));
        voicesBox.setBounds(c1.reduced(6, 22));

        layoutKnob(drawerRow.removeFromLeft(dCol), spreadSlider, spreadLabel);
        layoutKnob(drawerRow.removeFromLeft(dCol), hpSlider,     hpLabel);
        layoutKnob(drawerRow,                      toneSlider,   toneLabel);
    }
}
