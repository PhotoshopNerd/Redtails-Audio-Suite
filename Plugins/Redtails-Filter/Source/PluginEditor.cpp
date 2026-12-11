#include "PluginEditor.h"

void RedtailsFilterEditor::FilterLookAndFeel::drawRotarySlider(
    juce::Graphics& g,
    int x, int y, int width, int height,
    float sliderPos,
    float rotaryStartAngle,
    float rotaryEndAngle,
    juce::Slider&)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
    const float radius   = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre    = bounds.getCentre();
    const float angle    = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const float arcWidth = radius > 30.0f ? 4.2f : 3.0f;

    // Track arc
    juce::Path trackArc;
    trackArc.addCentredArc(centre.x, centre.y, radius - arcWidth, radius - arcWidth,
                           0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(theme.controlTrack);
    g.strokePath(trackArc, juce::PathStrokeType(arcWidth, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

    // Active Seafoam Teal value arc
    juce::Path valueArc;
    valueArc.addCentredArc(centre.x, centre.y, radius - arcWidth, radius - arcWidth,
                           0.0f, rotaryStartAngle, angle, true);
    g.setColour(theme.accent);
    g.strokePath(valueArc, juce::PathStrokeType(arcWidth, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

    // Machined dark anodized cap
    const float capRadius = radius - arcWidth * 2.2f;
    juce::ColourGradient capGrad(juce::Colour(0xff222b31), centre.x, centre.y - capRadius,
                                 juce::Colour(0xff12171b), centre.x, centre.y + capRadius, false);
    g.setGradientFill(capGrad);
    g.fillEllipse(centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);

    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.drawEllipse(centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f, 1.0f);

    // Indicator pointer
    juce::Path pointer;
    const float pointerLen = capRadius * 0.72f;
    pointer.addRoundedRectangle(-1.4f, -capRadius + 3.0f, 2.8f, pointerLen * 0.55f, 1.2f);
    g.setColour(theme.textPrimary);
    g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
}

void RedtailsFilterEditor::FilterLookAndFeel::drawComboBox(
    juce::Graphics& g, int width, int height, bool,
    int, int, int, int, juce::ComboBox&)
{
    const auto bounds = juce::Rectangle<float>(0.0f, 0.0f,
                                               static_cast<float>(width),
                                               static_cast<float>(height)).reduced(1.0f);
    g.setColour(theme.controlTrack);
    g.fillRoundedRectangle(bounds, 5.0f);

    g.setColour(theme.accent.withAlpha(0.45f));
    g.drawRoundedRectangle(bounds, 5.0f, 1.0f);

    // Dropdown chevron
    juce::Path arrow;
    const float cx = static_cast<float>(width) - 14.0f;
    const float cy = static_cast<float>(height) * 0.5f;
    arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
    arrow.lineTo(cx, cy + 2.5f);
    arrow.lineTo(cx + 4.0f, cy - 2.0f);

    g.setColour(theme.accent);
    g.strokePath(arrow, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
}

void RedtailsFilterEditor::FilterSweepScope::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff0b1013));
    g.fillRoundedRectangle(bounds, 6.0f);

    // Subtle logarithmic frequency gridlines (200 Hz, 1 kHz, 5 kHz)
    const float w = bounds.getWidth();
    const float h = bounds.getHeight();
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    for (float ratio : { 0.25f, 0.50f, 0.75f })
        g.drawHorizontalLine(static_cast<int>(bounds.getY() + h * ratio), bounds.getX() + 4.0f, bounds.getRight() - 4.0f);

    std::array<float, RedtailsFilterProcessor::kScopePoints> envHist {};
    std::array<float, RedtailsFilterProcessor::kScopePoints> cutoffHist {};
    processor.copyScopeHistory(envHist, cutoffHist);

    const float stepX = w / static_cast<float>(RedtailsFilterProcessor::kScopePoints - 1);

    // 1. Audio Envelope Silhouette (bottom-anchored filled waveform contour)
    juce::Path envSilhouette;
    envSilhouette.startNewSubPath(bounds.getX(), bounds.getBottom());
    for (int i = 0; i < RedtailsFilterProcessor::kScopePoints; ++i)
    {
        const float px = bounds.getX() + static_cast<float>(i) * stepX;
        const float py = bounds.getBottom() - envHist[static_cast<size_t>(i)] * (h * 0.72f);
        envSilhouette.lineTo(px, py);
    }
    envSilhouette.lineTo(bounds.getRight(), bounds.getBottom());
    envSilhouette.closeSubPath();

    juce::ColourGradient envGrad(theme.accent.withAlpha(0.26f), 0.0f, bounds.getY() + h * 0.25f,
                                 theme.accent.withAlpha(0.04f), 0.0f, bounds.getBottom(), false);
    g.setGradientFill(envGrad);
    g.fillPath(envSilhouette);

    // 2. Combined Envelope + LFO Cutoff Sweep Trace
    juce::Path sweepPath;
    for (int i = 0; i < RedtailsFilterProcessor::kScopePoints; ++i)
    {
        const float px = bounds.getX() + static_cast<float>(i) * stepX;
        const float normY = cutoffHist[static_cast<size_t>(i)];
        const float py = bounds.getBottom() - 6.0f - normY * (h - 14.0f);
        if (i == 0)
            sweepPath.startNewSubPath(px, py);
        else
            sweepPath.lineTo(px, py);
    }

    // Soft glow under sweep trace
    g.setColour(theme.accent.withAlpha(0.24f));
    g.strokePath(sweepPath, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

    // Crisp foreground sweep line
    g.setColour(theme.accent);
    g.strokePath(sweepPath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

    // Live resonant node dot at right edge
    const float lastNormY = cutoffHist.back();
    const float nodeX     = bounds.getRight() - 5.0f;
    const float nodeY     = bounds.getBottom() - 6.0f - lastNormY * (h - 14.0f);
    g.setColour(theme.textPrimary);
    g.fillEllipse(nodeX - 3.2f, nodeY - 3.2f, 6.4f, 6.4f);

    // Telemetry badge (live modulated cutoff Hz + filter mode + Q)
    const float liveHz = processor.getCurrentModulatedCutoffHz();
    const float liveQ  = processor.getCurrentResonanceQ();
    const int modeIdx  = processor.getCurrentFilterTypeIndex();
    const char* modeTag = (modeIdx == 1) ? "BP" : (modeIdx == 2 ? "HP" : "LP");

    juce::String freqText = (liveHz >= 1000.0f)
                                ? juce::String(liveHz / 1000.0f, 2) + " kHz"
                                : juce::String(static_cast<int>(std::round(liveHz))) + " Hz";
    juce::String badge = juce::String(modeTag) + "  |  " + freqText + "  |  Q " + juce::String(liveQ, 1);

    g.setColour(theme.textSecondary);
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText(badge, bounds.reduced(10.0f, 6.0f), juce::Justification::topRight);

    g.setColour(theme.accent.withAlpha(0.25f));
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
}

RedtailsFilterEditor::RedtailsFilterEditor(RedtailsFilterProcessor& p)
    : AudioProcessorEditor(&p),
      processorRef(p),
      theme(redtails::theme::getFilterTheme()),
      lookAndFeel(theme),
      sweepScope(p, theme)
{
    setLookAndFeel(&lookAndFeel);

    auto configureKnob = [this](juce::Slider& s, bool isPrimary)
    {
        s.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, isPrimary ? 74 : 62, 16);
        s.setColour(juce::Slider::textBoxTextColourId, theme.textSecondary);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible(s);
    };

    auto configureLabel = [this](juce::Label& l, const juce::String& text, float size)
    {
        l.setText(text, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        l.setFont(juce::FontOptions(size, juce::Font::bold));
        l.setColour(juce::Label::textColourId, theme.textPrimary);
        addAndMakeVisible(l);
    };

    // Primary 3 Knobs
    configureKnob(cutoffSlider, true);
    configureKnob(resonanceSlider, true);
    configureKnob(mixSlider, true);

    configureLabel(cutoffLabel, "CUTOFF", 12.0f);
    configureLabel(resonanceLabel, "RESONANCE", 12.0f);
    configureLabel(mixLabel, "MIX", 12.0f);

    cutoffAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "cutoff", cutoffSlider);
    resonanceAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "resonance", resonanceSlider);
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "mix", mixSlider);

    // Visualizer
    addAndMakeVisible(sweepScope);

    // Drawer Toggle Button
    drawerToggleButton.setColour(juce::TextButton::buttonColourId, theme.controlTrack);
    drawerToggleButton.setColour(juce::TextButton::textColourOffId, theme.textPrimary);
    drawerToggleButton.onClick = [this] { toggleDrawer(); };
    addAndMakeVisible(drawerToggleButton);

    // Slide-Out Drawer Controls
    filterTypeBox.addItemList({ "Low-Pass", "Band-Pass", "High-Pass" }, 1);
    filterTypeBox.setColour(juce::ComboBox::textColourId, theme.textPrimary);
    addChildComponent(filterTypeBox);

    configureKnob(envSensSlider, false);
    configureKnob(lfoDepthSlider, false);
    configureKnob(lfoRateSlider, false);
    envSensSlider.setVisible(false);
    lfoDepthSlider.setVisible(false);
    lfoRateSlider.setVisible(false);

    configureLabel(filterTypeLabel, "FILTER TYPE", 10.0f);
    configureLabel(envSensLabel, "ENV SENS", 10.0f);
    configureLabel(lfoDepthLabel, "LFO DEPTH", 10.0f);
    configureLabel(lfoRateLabel, "LFO RATE", 10.0f);
    filterTypeLabel.setVisible(false);
    envSensLabel.setVisible(false);
    lfoDepthLabel.setVisible(false);
    lfoRateLabel.setVisible(false);

    filterTypeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processorRef.getAPVTS(), "filter_type", filterTypeBox);
    envSensAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "env_sens", envSensSlider);
    lfoDepthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "lfo_depth", lfoDepthSlider);
    lfoRateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "lfo_rate", lfoRateSlider);

    setSize(kBaseWidth, kCollapsedHeight);
    startTimerHz(60);
}

RedtailsFilterEditor::~RedtailsFilterEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void RedtailsFilterEditor::toggleDrawer()
{
    drawerOpen = !drawerOpen;
    drawerToggleButton.setButtonText(drawerOpen ? "HIDE MODULATION" : "MODULATION");
}

void RedtailsFilterEditor::updateWindowBounds()
{
    const int targetHeight = kCollapsedHeight + static_cast<int>(std::round(drawerProgress * kDrawerHeight));
    if (getHeight() != targetHeight)
        setSize(kBaseWidth, targetHeight);
}

void RedtailsFilterEditor::timerCallback()
{
    const float targetProgress = drawerOpen ? 1.0f : 0.0f;
    if (std::abs(drawerProgress - targetProgress) > 0.005f)
    {
        drawerProgress += (targetProgress - drawerProgress) * 0.24f;
        updateWindowBounds();
        resized();
        repaint();
    }
    else if (drawerProgress != targetProgress)
    {
        drawerProgress = targetProgress;
        updateWindowBounds();
        resized();
        repaint();
    }

    sweepScope.repaint();
}

void RedtailsFilterEditor::paint(juce::Graphics& g)
{
    g.fillAll(theme.chassisBg);

    const auto fullBounds = getLocalBounds().toFloat();
    const auto leftCheek  = fullBounds.withWidth(static_cast<float>(kEndcheekWidth));
    const auto rightCheek = fullBounds.withLeft(fullBounds.getRight() - static_cast<float>(kEndcheekWidth));

    // Procedural Carbon Weave endcheeks
    redtails::theme::EndcheekRenderer::drawEndcheek(g, leftCheek, theme.endcheek, true);
    redtails::theme::EndcheekRenderer::drawEndcheek(g, rightCheek, theme.endcheek, false);

    // Main faceplate
    auto faceplate = fullBounds.reduced(static_cast<float>(kEndcheekWidth), 0.0f);
    g.setColour(theme.faceplateBg);
    g.fillRect(faceplate);

    // Header bar
    auto headerArea = faceplate.removeFromTop(42.0f);
    g.setColour(juce::Colours::black.withAlpha(0.28f));
    g.fillRect(headerArea);

    g.setColour(theme.accent);
    g.fillRect(headerArea.getX(), headerArea.getBottom() - 1.5f, headerArea.getWidth(), 1.5f);

    g.setColour(theme.textPrimary);
    g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    g.drawText("REDTAILS FILTER", headerArea.reduced(14.0f, 0.0f), juce::Justification::centredLeft);

    g.setColour(theme.textSecondary);
    g.setFont(juce::FontOptions(10.0f, juce::Font::plain));
    g.drawText("RESONANT ENVELOPE & LFO SWEEPER", headerArea.reduced(14.0f, 0.0f), juce::Justification::centredRight);

    // Slide-out drawer background when expanded
    if (drawerProgress > 0.01f)
    {
        auto drawerArea = faceplate.withTop(static_cast<float>(kCollapsedHeight));
        g.setColour(theme.drawerBg);
        g.fillRect(drawerArea);

        g.setColour(theme.accent.withAlpha(0.35f));
        g.drawHorizontalLine(kCollapsedHeight, drawerArea.getX(), drawerArea.getRight());
    }
}

void RedtailsFilterEditor::resized()
{
    auto area = getLocalBounds().reduced(kEndcheekWidth, 0);
    area.removeFromTop(42); // Header

    // WaveScopeVisualizer (audio silhouette + cutoff sweep trace)
    auto visBounds = area.removeFromTop(104).reduced(14, 10);
    sweepScope.setBounds(visBounds);

    // Primary 3-Knob Deck: CUTOFF | RESONANCE | MIX
    auto deckArea = area.removeFromTop(164).reduced(18, 6);
    const int colW = deckArea.getWidth() / 3;

    auto col1 = deckArea.removeFromLeft(colW);
    auto col2 = deckArea.removeFromLeft(colW);
    auto col3 = deckArea;

    cutoffLabel.setBounds(col1.removeFromTop(20));
    cutoffSlider.setBounds(col1.reduced(14, 2));

    resonanceLabel.setBounds(col2.removeFromTop(20));
    resonanceSlider.setBounds(col2.reduced(14, 2));

    mixLabel.setBounds(col3.removeFromTop(20));
    mixSlider.setBounds(col3.reduced(14, 2));

    // Footer bar with drawer toggle
    auto footerArea = getLocalBounds()
                          .reduced(kEndcheekWidth, 0)
                          .withTop(kCollapsedHeight - 34)
                          .withHeight(28)
                          .reduced(14, 0);
    drawerToggleButton.setBounds(footerArea.removeFromRight(124));

    // Slide-Out Drawer (4 columns: FILTER TYPE | ENV SENS | LFO DEPTH | LFO RATE)
    const bool showDrawer = drawerProgress > 0.05f;
    auto drawerArea = getLocalBounds()
                          .reduced(kEndcheekWidth, 0)
                          .withTop(kCollapsedHeight + 10)
                          .withHeight(kDrawerHeight - 18)
                          .reduced(14, 0);

    const int dColW = drawerArea.getWidth() / 4;
    auto dCol1 = drawerArea.removeFromLeft(dColW).reduced(6, 0);
    auto dCol2 = drawerArea.removeFromLeft(dColW).reduced(4, 0);
    auto dCol3 = drawerArea.removeFromLeft(dColW).reduced(4, 0);
    auto dCol4 = drawerArea.reduced(4, 0);

    filterTypeLabel.setVisible(showDrawer);
    filterTypeBox.setVisible(showDrawer);
    filterTypeLabel.setBounds(dCol1.removeFromTop(16));
    filterTypeBox.setBounds(dCol1.withSizeKeepingCentre(dCol1.getWidth(), 30));

    envSensLabel.setVisible(showDrawer);
    envSensSlider.setVisible(showDrawer);
    envSensLabel.setBounds(dCol2.removeFromTop(16));
    envSensSlider.setBounds(dCol2);

    lfoDepthLabel.setVisible(showDrawer);
    lfoDepthSlider.setVisible(showDrawer);
    lfoDepthLabel.setBounds(dCol3.removeFromTop(16));
    lfoDepthSlider.setBounds(dCol3);

    lfoRateLabel.setVisible(showDrawer);
    lfoRateSlider.setVisible(showDrawer);
    lfoRateLabel.setBounds(dCol4.removeFromTop(16));
    lfoRateSlider.setBounds(dCol4);
}
