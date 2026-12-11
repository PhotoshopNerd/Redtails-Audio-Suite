#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeReverbTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS REVERB";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  \xE2\x80\xA2  8X8 FDN SPATIAL REVERB";
    t.accentColor    = juce::Colour(0xff6366f1); // Royal Indigo
    t.accentGlow     = juce::Colour(0xff818cf8);
    t.chassisTop     = juce::Colour(0xff181926);
    t.chassisBottom  = juce::Colour(0xff0f1019);
    t.endcheekBase   = juce::Colour(0xff64748b); // Brushed Aluminum
    t.endcheekStyle  = SingleSuite::EndcheekStyle::BrushedAluminum;
    return t;
}
} // namespace

RedtailsReverbAudioProcessorEditor::RedtailsReverbAudioProcessorEditor(RedtailsReverbAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      lookAndFeel(makeReverbTheme()),
      visualizer(p.getWetFIFO(), p.apvts, makeReverbTheme().accentColor)
{
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(visualizer);

    const auto& theme = lookAndFeel.getTheme();

    // Hero Macro Knob
    macroSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    macroSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 78, 19);
    macroSlider.textFromValueFunction = [](double v) {
        return juce::String(juce::roundToInt(v * 100.0)) + "%";
    };
    macroSlider.valueFromTextFunction = [](const juce::String& t) {
        return juce::jlimit(0.0, 1.0, t.trimCharactersAtEnd("% ").getDoubleValue() / 100.0);
    };
    addAndMakeVisible(macroSlider);

    macroTitleLabel.setText("SPACE CHARACTER", juce::dontSendNotification);
    macroTitleLabel.setJustificationType(juce::Justification::centred);
    macroTitleLabel.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    addAndMakeVisible(macroTitleLabel);

    leftEndpointLabel.setText("SMALL & BRIGHT", juce::dontSendNotification);
    leftEndpointLabel.setJustificationType(juce::Justification::centredLeft);
    leftEndpointLabel.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    leftEndpointLabel.setColour(juce::Label::textColourId, juce::Colour(0xff94a3b8));
    addAndMakeVisible(leftEndpointLabel);

    rightEndpointLabel.setText("LARGE & DARK", juce::dontSendNotification);
    rightEndpointLabel.setJustificationType(juce::Justification::centredRight);
    rightEndpointLabel.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    rightEndpointLabel.setColour(juce::Label::textColourId, theme.accentColor.brighter(0.25f));
    addAndMakeVisible(rightEndpointLabel);

    // Dry / Wet Mix Knob
    mixSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    mixSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 19);
    mixSlider.textFromValueFunction = [](double v) {
        return juce::String(juce::roundToInt(v * 100.0)) + "%";
    };
    mixSlider.valueFromTextFunction = [](const juce::String& t) {
        return juce::jlimit(0.0, 1.0, t.trimCharactersAtEnd("% ").getDoubleValue() / 100.0);
    };
    addAndMakeVisible(mixSlider);

    mixLabel.setText("DRY / WET", juce::dontSendNotification);
    mixLabel.setJustificationType(juce::Justification::centred);
    mixLabel.setFont(juce::FontOptions(11.5f, juce::Font::bold));
    addAndMakeVisible(mixLabel);

    // Edit Drawer Toggle + Sync All Button
    editButton.setClickingTogglesState(true);
    editButton.onClick = [this] { updateDrawerVisibility(); };
    addAndMakeVisible(editButton);

    drawerHintLabel.setText("MANUAL OVERRIDES HOLD UNTIL MACRO PICK-UP", juce::dontSendNotification);
    drawerHintLabel.setJustificationType(juce::Justification::centredLeft);
    drawerHintLabel.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    drawerHintLabel.setColour(juce::Label::textColourId, juce::Colour(0xff7c8594));
    addAndMakeVisible(drawerHintLabel);

    syncButton.onClick = [this] {
        processor.getMacroController().resetAllToMacro();
        refreshOverrideHighlights();
    };
    addAndMakeVisible(syncButton);

    // Drawer Individual Parameter Knobs (2 rows x 5 columns)
    const auto& specs = processor.getMacroController().getSpecs();
    for (size_t i = 0; i < RedtailsReverbAudioProcessor::kNumMacroTargets; ++i) {
        auto& s = drawerSliders[i];
        auto& l = drawerLabels[i];

        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
        s.setTextValueSuffix(specs[i].suffix);
        addAndMakeVisible(s);

        l.setText(specs[i].displayName, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        l.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        addAndMakeVisible(l);

        drawerAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.apvts, specs[i].paramID, s);
    }

    macroAttachment  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, "macro", macroSlider);
    mixAttachment    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, "mix", mixSlider);
    drawerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "drawerOpen", editButton);

    updateDrawerVisibility();
    refreshOverrideHighlights();
    startTimerHz(20);
}

RedtailsReverbAudioProcessorEditor::~RedtailsReverbAudioProcessorEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void RedtailsReverbAudioProcessorEditor::paint(juce::Graphics& g) {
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

    g.setColour(theme.accentColor.withAlpha(0.88f));
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawText(theme.pluginSubtitle, headerArea, juce::Justification::centredLeft);

    // Subtle panel separator between Macro Hero and Mix knob
    const float innerLeft  = static_cast<float>(kEndcheekWidth + 14);
    const float innerRight = bounds.getWidth() - static_cast<float>(kEndcheekWidth + 14);
    const float splitX     = innerLeft + (innerRight - innerLeft) * 0.63f;
    g.setColour(juce::Colour(0xff262b36));
    g.drawVerticalLine(static_cast<int>(splitX), 152.0f, static_cast<float>(kCollapsedHeight - 16));

    if (editButton.getToggleState()) {
        g.setColour(juce::Colour(0xff2c313d));
        g.drawHorizontalLine(kCollapsedHeight - 2, innerLeft, innerRight);
    }
}

void RedtailsReverbAudioProcessorEditor::resized() {
    auto inner = getLocalBounds().reduced(kEndcheekWidth + 14, 12);

    auto topBar = inner.removeFromTop(34);
    editButton.setBounds(topBar.removeFromRight(68).reduced(0, 4));

    inner.removeFromTop(8);
    visualizer.setBounds(inner.removeFromTop(84));
    inner.removeFromTop(12);

    // Primary 2-knob section (Macro Hero + Dry/Wet Mix)
    auto mainRow  = inner.removeFromTop(162);
    auto macroCol = mainRow.removeFromLeft(static_cast<int>(mainRow.getWidth() * 0.63f));
    mainRow.removeFromLeft(8);
    auto mixCol   = mainRow;

    macroTitleLabel.setBounds(macroCol.removeFromTop(18));
    auto endpointsRow = macroCol.removeFromBottom(16);
    leftEndpointLabel.setBounds(endpointsRow.removeFromLeft(endpointsRow.getWidth() / 2).reduced(6, 0));
    rightEndpointLabel.setBounds(endpointsRow.reduced(6, 0));
    macroSlider.setBounds(macroCol.reduced(24, 0));

    mixLabel.setBounds(mixCol.removeFromTop(18));
    mixCol.removeFromBottom(14);
    mixSlider.setBounds(mixCol.reduced(14, 6));

    // Slide-out Edit Drawer (5 x 2 grid)
    if (editButton.getToggleState()) {
        inner.removeFromTop(14);
        auto drawerHeader = inner.removeFromTop(22);
        syncButton.setBounds(drawerHeader.removeFromRight(74));
        drawerHintLabel.setBounds(drawerHeader);

        inner.removeFromTop(6);

        constexpr size_t kNumTargets = RedtailsReverbAudioProcessor::kNumMacroTargets;
        constexpr size_t topCount = (kNumTargets + 1) / 2;
        constexpr size_t botCount = kNumTargets - topCount;

        auto row1 = inner.removeFromTop(82);
        const int colW1 = row1.getWidth() / static_cast<int>(topCount);
        for (size_t i = 0; i < topCount; ++i) {
            auto cell = (i + 1 == topCount) ? row1 : row1.removeFromLeft(colW1);
            drawerLabels[i].setBounds(cell.removeFromTop(15));
            drawerSliders[i].setBounds(cell.reduced(2, 0));
        }

        inner.removeFromTop(6);
        auto row2 = inner.removeFromTop(82);
        const int colW2 = row2.getWidth() / static_cast<int>(std::max<size_t>(1, botCount));
        for (size_t i = 0; i < botCount; ++i) {
            const size_t idx = topCount + i;
            auto cell = (i + 1 == botCount) ? row2 : row2.removeFromLeft(colW2);
            drawerLabels[idx].setBounds(cell.removeFromTop(15));
            drawerSliders[idx].setBounds(cell.reduced(2, 0));
        }
    }
}

void RedtailsReverbAudioProcessorEditor::updateDrawerVisibility() {
    const bool open = editButton.getToggleState();
    drawerHintLabel.setVisible(open);
    syncButton.setVisible(open);
    for (size_t i = 0; i < RedtailsReverbAudioProcessor::kNumMacroTargets; ++i) {
        drawerSliders[i].setVisible(open);
        drawerLabels[i].setVisible(open);
    }
    setSize(kWidth, open ? kExpandedHeight : kCollapsedHeight);
}

void RedtailsReverbAudioProcessorEditor::refreshOverrideHighlights() {
    const auto& specs = processor.getMacroController().getSpecs();
    const auto& theme = lookAndFeel.getTheme();
    const bool anyOv  = processor.getMacroController().hasAnyOverride();
    syncButton.setEnabled(anyOv);

    for (size_t i = 0; i < RedtailsReverbAudioProcessor::kNumMacroTargets; ++i) {
        const bool ov = processor.getMacroController().isOverridden(i);
        const juce::String targetText = ov
            ? (juce::String::fromUTF8("\xe2\x80\xa2 ") + specs[i].displayName)
            : juce::String(specs[i].displayName);
        const juce::Colour targetCol = ov
            ? theme.accentColor.brighter(0.35f)
            : juce::Colour(0xffcbd5e1);

        if (drawerLabels[i].getText() != targetText)
            drawerLabels[i].setText(targetText, juce::dontSendNotification);
        drawerLabels[i].setColour(juce::Label::textColourId, targetCol);
    }
}

void RedtailsReverbAudioProcessorEditor::timerCallback() {
    if (editButton.getToggleState())
        refreshOverrideHighlights();
}
