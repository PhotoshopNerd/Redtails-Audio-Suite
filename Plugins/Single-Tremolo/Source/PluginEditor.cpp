#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeTremoloTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "SINGLE-TREMOLO";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  •  OPTICAL PULSE";
    t.accentColor    = juce::Colour(0xfff59e0b); // Warm Amber
    t.accentGlow     = juce::Colour(0xfffbbf24);
    t.chassisTop     = juce::Colour(0xff1c1f26);
    t.chassisBottom  = juce::Colour(0xff12141a);
    t.endcheekBase   = juce::Colour(0xff5c3a21); // Vintage Walnut Wood
    t.endcheekStyle  = SingleSuite::EndcheekStyle::WalnutWood;
    return t;
}
} // namespace

SingleTremoloAudioProcessorEditor::SingleTremoloAudioProcessorEditor(SingleTremoloAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      lookAndFeel(makeTremoloTheme()),
      visualizer(p.getAudioFIFO(), p.getModFIFO(), makeTremoloTheme().accentColor)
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

    setupKnob(rateSlider,  rateLabel,  "RATE",  " Hz");
    setupKnob(depthSlider, depthLabel, "DEPTH", "");
    setupKnob(mixSlider,   mixLabel,   "MIX",   "");

    editButton.setClickingTogglesState(true);
    editButton.onClick = [this] { updateDrawerVisibility(); };
    addAndMakeVisible(editButton);

    // Drawer controls
    waveformBox.addItemList({ "Sine", "Triangle", "Square", "Ramp" }, 1);
    addAndMakeVisible(waveformBox);
    waveformLabel.setText("WAVEFORM", juce::dontSendNotification);
    waveformLabel.setJustificationType(juce::Justification::centred);
    waveformLabel.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    addAndMakeVisible(waveformLabel);

    setupKnob(stereoSlider, stereoLabel, "STEREO SPREAD", " deg");

    rateAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "rate", rateSlider);
    depthAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "depth", depthSlider);
    mixAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "mix", mixSlider);
    stereoAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "stereoPhase", stereoSlider);
    waveAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, "waveform", waveformBox);
    drawerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "drawerOpen", editButton);

    updateDrawerVisibility();
}

SingleTremoloAudioProcessorEditor::~SingleTremoloAudioProcessorEditor() {
    setLookAndFeel(nullptr);
}

void SingleTremoloAudioProcessorEditor::updateDrawerVisibility() {
    const bool open = editButton.getToggleState();
    waveformBox.setVisible(open);
    waveformLabel.setVisible(open);
    stereoSlider.setVisible(open);
    stereoLabel.setVisible(open);
    setSize(kWidth, open ? kExpandedHeight : kCollapsedHeight);
}

void SingleTremoloAudioProcessorEditor::paint(juce::Graphics& g) {
    const auto bounds = getLocalBounds().toFloat();
    const auto& theme = lookAndFeel.getTheme();

    // Main chassis gradient
    juce::ColourGradient chassis(theme.chassisTop, 0.0f, 0.0f, theme.chassisBottom, 0.0f, bounds.getBottom(), false);
    g.setGradientFill(chassis);
    g.fillRect(bounds);

    // Procedural textured endcheeks
    lookAndFeel.drawEndcheek(g, bounds.withWidth(static_cast<float>(kEndcheekWidth)), true);
    lookAndFeel.drawEndcheek(g, bounds.withTrimmedLeft(bounds.getWidth() - static_cast<float>(kEndcheekWidth)), false);

    // Header text
    const auto headerArea = bounds.reduced(static_cast<float>(kEndcheekWidth + 16), 12.0f).removeFromTop(34.0f);
    g.setColour(juce::Colour(0xfff1f5f9));
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText(theme.pluginTitle, headerArea.removeFromTop(20.0f), juce::Justification::centredLeft);

    g.setColour(theme.accentColor.withAlpha(0.85f));
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawText(theme.pluginSubtitle, headerArea, juce::Justification::centredLeft);

    // Drawer divider line when expanded
    if (editButton.getToggleState()) {
        g.setColour(juce::Colour(0xff2c313d));
        g.drawHorizontalLine(kCollapsedHeight - 4, static_cast<float>(kEndcheekWidth + 14),
                             bounds.getWidth() - static_cast<float>(kEndcheekWidth + 14));
    }
}

void SingleTremoloAudioProcessorEditor::resized() {
    auto inner = getLocalBounds().reduced(kEndcheekWidth + 14, 12);

    // Top bar: title left, EDIT button right
    auto topBar = inner.removeFromTop(34);
    editButton.setBounds(topBar.removeFromRight(68).reduced(0, 4));

    inner.removeFromTop(8);
    visualizer.setBounds(inner.removeFromTop(82));
    inner.removeFromTop(14);

    // Main 3 knobs row (Rate, Depth, Mix)
    auto knobRow = inner.removeFromTop(144);
    const int colW = knobRow.getWidth() / 3;

    auto layoutKnob = [](juce::Rectangle<int> cell, juce::Slider& s, juce::Label& l) {
        l.setBounds(cell.removeFromTop(18));
        s.setBounds(cell.reduced(6, 2));
    };

    layoutKnob(knobRow.removeFromLeft(colW), rateSlider,  rateLabel);
    layoutKnob(knobRow.removeFromLeft(colW), depthSlider, depthLabel);
    layoutKnob(knobRow,                      mixSlider,   mixLabel);

    // Slide-out drawer row
    if (editButton.getToggleState()) {
        inner.removeFromTop(16);
        auto drawerRow = inner.removeFromTop(92);
        auto leftHalf = drawerRow.removeFromLeft(drawerRow.getWidth() / 2);
        waveformLabel.setBounds(leftHalf.removeFromTop(18));
        waveformBox.setBounds(leftHalf.reduced(24, 18));

        stereoLabel.setBounds(drawerRow.removeFromTop(18));
        stereoSlider.setBounds(drawerRow.reduced(34, 0));
    }
}
