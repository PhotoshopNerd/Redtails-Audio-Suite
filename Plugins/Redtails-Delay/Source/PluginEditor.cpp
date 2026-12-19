#include "PluginEditor.h"

namespace {
SingleSuite::PluginTheme makeDelayTheme() {
    SingleSuite::PluginTheme t;
    t.pluginTitle    = "REDTAILS DELAY";
    t.pluginSubtitle = "REDTAILS AUDIO LAB  \xE2\x80\xA2  TEMPO-SYNCED DIGITAL DELAY";
    t.accentColor    = juce::Colour(0xff10b981); // Emerald Green
    t.accentGlow     = juce::Colour(0xff34d399);
    t.chassisTop     = juce::Colour(0xff171f1d);
    t.chassisBottom  = juce::Colour(0xff0f1513);
    t.endcheekBase   = juce::Colour(0xff1e293b); // Tolex Leather
    t.endcheekStyle  = SingleSuite::EndcheekStyle::TolexLeather;
    return t;
}
} // namespace

RedtailsDelayAudioProcessorEditor::RedtailsDelayAudioProcessorEditor(RedtailsDelayAudioProcessor& p)
    : AudioProcessorEditor(&p),
      lookAndFeel(makeDelayTheme()),
      visualizer(p.getAudioFIFO(), p.getVizDelayMs(), p.getVizFeedback(), p.getVizPingPong(), makeDelayTheme().accentColor)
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

    setupKnob(timeSlider,     timeLabel,     "TIME",     " ms");
    setupKnob(feedbackSlider, feedbackLabel, "FEEDBACK", "");
    setupKnob(mixSlider,      mixLabel,      "MIX",      "");

    // Synced subdivision rotary knob (shares the TIME slot when BPM Sync is ON)
    syncDivSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    syncDivSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
    syncDivSlider.textFromValueFunction = [](double v) {
        const auto& labels = RedtailsDelayAudioProcessor::getSyncDivisionLabels();
        const int idx = juce::jlimit(0, labels.size() - 1, juce::roundToInt(v));
        return labels[idx];
    };
    syncDivSlider.valueFromTextFunction = [](const juce::String& t) {
        const auto& labels = RedtailsDelayAudioProcessor::getSyncDivisionLabels();
        const int idx = labels.indexOf(t.trim());
        return static_cast<double>(idx >= 0 ? idx : 5);
    };
    addAndMakeVisible(syncDivSlider);

    editButton.setClickingTogglesState(true);
    editButton.onClick = [this] { updateDrawerVisibility(); };
    addAndMakeVisible(editButton);

    bpmSyncButton.setClickingTogglesState(true);
    bpmSyncButton.onClick = [this] { updateTimeControlVisibility(); };
    addAndMakeVisible(bpmSyncButton);

    pingPongButton.setClickingTogglesState(true);
    addAndMakeVisible(pingPongButton);

    setupKnob(lowCutSlider,  lowCutLabel,  "LOW CUT",  " Hz");
    setupKnob(highCutSlider, highCutLabel, "HIGH CUT", " Hz");

    timeAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "timeMs", timeSlider);
    syncDivAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "syncDiv", syncDivSlider);
    fbAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "feedback", feedbackSlider);
    mixAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "mix", mixSlider);
    lowAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "lowCut", lowCutSlider);
    highAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "highCut", highCutSlider);
    syncAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "bpmSync", bpmSyncButton);
    ppAtt      = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "pingPong", pingPongButton);
    drawerAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "drawerOpen", editButton);

    updateTimeControlVisibility();
    updateDrawerVisibility();
}

RedtailsDelayAudioProcessorEditor::~RedtailsDelayAudioProcessorEditor() {
    setLookAndFeel(nullptr);
}

void RedtailsDelayAudioProcessorEditor::updateTimeControlVisibility() {
    const bool synced = bpmSyncButton.getToggleState();
    syncDivSlider.setVisible(synced);
    timeSlider.setVisible(!synced);
    if (synced)
        syncDivSlider.updateText();
    else
        timeSlider.updateText();
}

void RedtailsDelayAudioProcessorEditor::updateDrawerVisibility() {
    const bool open = editButton.getToggleState();
    bpmSyncButton.setVisible(open);
    pingPongButton.setVisible(open);
    lowCutSlider.setVisible(open);
    lowCutLabel.setVisible(open);
    highCutSlider.setVisible(open);
    highCutLabel.setVisible(open);
    setSize(kWidth, open ? kExpandedHeight : kCollapsedHeight);
}

void RedtailsDelayAudioProcessorEditor::paint(juce::Graphics& g) {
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

void RedtailsDelayAudioProcessorEditor::resized() {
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

    auto timeCell = knobRow.removeFromLeft(colW);
    timeLabel.setBounds(timeCell.removeFromTop(18));
    auto timeKnobBounds = timeCell.reduced(6, 2);
    timeSlider.setBounds(timeKnobBounds);
    syncDivSlider.setBounds(timeKnobBounds);

    layoutKnob(knobRow.removeFromLeft(colW), feedbackSlider, feedbackLabel);
    layoutKnob(knobRow,                      mixSlider,      mixLabel);

    if (editButton.getToggleState()) {
        inner.removeFromTop(16);
        auto drawerRow = inner.removeFromTop(96);
        const int dCol = drawerRow.getWidth() / 3;

        auto c1 = drawerRow.removeFromLeft(dCol).reduced(16, 10);
        bpmSyncButton.setBounds(c1.removeFromTop(32));
        c1.removeFromTop(10);
        pingPongButton.setBounds(c1.removeFromTop(32));

        layoutKnob(drawerRow.removeFromLeft(dCol), lowCutSlider,  lowCutLabel);
        layoutKnob(drawerRow,                      highCutSlider, highCutLabel);
    }
}
