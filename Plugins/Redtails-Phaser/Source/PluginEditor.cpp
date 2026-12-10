#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makePhaserTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS PHASER";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  •  ANALOG NOTCH SWEEP";
    t.accentColor    = juce::Colour(0xffa855f7); // Violet Purple
    t.accentGlow     = juce::Colour(0xffc084fc);
    t.chassisTop     = juce::Colour(0xff1c1926);
    t.chassisBottom  = juce::Colour(0xff12101a);
    t.endcheekBase   = juce::Colour(0xff785a28); // Hammered Brass
    t.endcheekStyle  = SingleSuite::EndcheekStyle::HammeredBrass;
    return t;
}
} // namespace

RedtailsPhaserAudioProcessorEditor::RedtailsPhaserAudioProcessorEditor(RedtailsPhaserAudioProcessor& p)
    : AudioProcessorEditor(&p),
      lookAndFeel(makePhaserTheme()),
      visualizer(p.getAudioFIFO(), p.getModFIFO(), makePhaserTheme().accentColor)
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

    setupKnob(sweepSlider,    sweepLabel,    "SWEEP",    "");
    setupKnob(feedbackSlider, feedbackLabel, "FEEDBACK", "");
    setupKnob(mixSlider,      mixLabel,      "MIX",      "");

    editButton.setClickingTogglesState(true);
    editButton.onClick = [this] { updateDrawerVisibility(); };
    addAndMakeVisible(editButton);

    stagesBox.addItemList({ "4 Stages", "6 Stages", "8 Stages" }, 1);
    addAndMakeVisible(stagesBox);
    stagesLabel.setText("STAGES", juce::dontSendNotification);
    stagesLabel.setJustificationType(juce::Justification::centred);
    stagesLabel.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    addAndMakeVisible(stagesLabel);

    setupKnob(rateSlider,   rateLabel,   "RATE",   " Hz");
    setupKnob(centerSlider, centerLabel, "CENTER", " Hz");

    sweepAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "sweep", sweepSlider);
    fbAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "feedback", feedbackSlider);
    mixAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "mix", mixSlider);
    rateAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "rate", rateSlider);
    centerAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "centerFreq", centerSlider);
    stagesAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, "stages", stagesBox);
    drawerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "drawerOpen", editButton);

    updateDrawerVisibility();
}

RedtailsPhaserAudioProcessorEditor::~RedtailsPhaserAudioProcessorEditor() {
    setLookAndFeel(nullptr);
}

void RedtailsPhaserAudioProcessorEditor::updateDrawerVisibility() {
    const bool open = editButton.getToggleState();
    stagesBox.setVisible(open);
    stagesLabel.setVisible(open);
    rateSlider.setVisible(open);
    rateLabel.setVisible(open);
    centerSlider.setVisible(open);
    centerLabel.setVisible(open);
    setSize(kWidth, open ? kExpandedHeight : kCollapsedHeight);
}

void RedtailsPhaserAudioProcessorEditor::paint(juce::Graphics& g) {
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

void RedtailsPhaserAudioProcessorEditor::resized() {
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

    layoutKnob(knobRow.removeFromLeft(colW), sweepSlider,    sweepLabel);
    layoutKnob(knobRow.removeFromLeft(colW), feedbackSlider, feedbackLabel);
    layoutKnob(knobRow,                      mixSlider,      mixLabel);

    if (editButton.getToggleState()) {
        inner.removeFromTop(16);
        auto drawerRow = inner.removeFromTop(96);
        const int dCol = drawerRow.getWidth() / 3;

        auto c1 = drawerRow.removeFromLeft(dCol);
        stagesLabel.setBounds(c1.removeFromTop(18));
        stagesBox.setBounds(c1.reduced(10, 22));

        layoutKnob(drawerRow.removeFromLeft(dCol), rateSlider,   rateLabel);
        layoutKnob(drawerRow,                      centerSlider, centerLabel);
    }
}
