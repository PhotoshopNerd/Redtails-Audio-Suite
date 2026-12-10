#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeFlangerTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS FLANGER";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  •  JET COMB SWEEP";
    t.accentColor    = juce::Colour(0xffef4444); // Crimson Red
    t.accentGlow     = juce::Colour(0xfff87171);
    t.chassisTop     = juce::Colour(0xff1d1a1e);
    t.chassisBottom  = juce::Colour(0xff121014);
    t.endcheekBase   = juce::Colour(0xff27272a); // Carbon Weave
    t.endcheekStyle  = SingleSuite::EndcheekStyle::CarbonWeave;
    return t;
}
} // namespace

RedtailsFlangerAudioProcessorEditor::RedtailsFlangerAudioProcessorEditor(RedtailsFlangerAudioProcessor& p)
    : AudioProcessorEditor(&p),
      lookAndFeel(makeFlangerTheme()),
      visualizer(p.getAudioFIFO(), p.getModFIFO(), makeFlangerTheme().accentColor)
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

    setupKnob(sweepSlider, sweepLabel, "SWEEP", "");
    setupKnob(jetSlider,   jetLabel,   "JET",   "");
    setupKnob(mixSlider,   mixLabel,   "MIX",   "");

    editButton.setClickingTogglesState(true);
    editButton.onClick = [this] { updateDrawerVisibility(); };
    addAndMakeVisible(editButton);

    setupKnob(rateSlider,   rateLabel,   "RATE",   " Hz");
    setupKnob(manualSlider, manualLabel, "MANUAL", " ms");
    setupKnob(stereoSlider, stereoLabel, "STEREO", " deg");

    polarityBox.addItemList({ "Positive", "Negative" }, 1);
    addAndMakeVisible(polarityBox);
    polarityLabel.setText("POLARITY", juce::dontSendNotification);
    polarityLabel.setJustificationType(juce::Justification::centred);
    polarityLabel.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    addAndMakeVisible(polarityLabel);

    sweepAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "sweep", sweepSlider);
    jetAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "jet", jetSlider);
    mixAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "mix", mixSlider);
    rateAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "rate", rateSlider);
    manualAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "manual", manualSlider);
    stereoAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "stereo", stereoSlider);
    polarityAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, "polarity", polarityBox);
    drawerAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "drawerOpen", editButton);

    updateDrawerVisibility();
}

RedtailsFlangerAudioProcessorEditor::~RedtailsFlangerAudioProcessorEditor() {
    setLookAndFeel(nullptr);
}

void RedtailsFlangerAudioProcessorEditor::updateDrawerVisibility() {
    const bool open = editButton.getToggleState();
    rateSlider.setVisible(open);
    rateLabel.setVisible(open);
    manualSlider.setVisible(open);
    manualLabel.setVisible(open);
    polarityBox.setVisible(open);
    polarityLabel.setVisible(open);
    stereoSlider.setVisible(open);
    stereoLabel.setVisible(open);
    setSize(kWidth, open ? kExpandedHeight : kCollapsedHeight);
}

void RedtailsFlangerAudioProcessorEditor::paint(juce::Graphics& g) {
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

void RedtailsFlangerAudioProcessorEditor::resized() {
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

    layoutKnob(knobRow.removeFromLeft(colW), sweepSlider, sweepLabel);
    layoutKnob(knobRow.removeFromLeft(colW), jetSlider,   jetLabel);
    layoutKnob(knobRow,                      mixSlider,   mixLabel);

    if (editButton.getToggleState()) {
        inner.removeFromTop(16);
        auto drawerRow = inner.removeFromTop(96);
        const int dCol = drawerRow.getWidth() / 4;

        layoutKnob(drawerRow.removeFromLeft(dCol), rateSlider,   rateLabel);
        layoutKnob(drawerRow.removeFromLeft(dCol), manualSlider, manualLabel);

        auto c3 = drawerRow.removeFromLeft(dCol);
        polarityLabel.setBounds(c3.removeFromTop(18));
        polarityBox.setBounds(c3.reduced(6, 22));

        layoutKnob(drawerRow, stereoSlider, stereoLabel);
    }
}
