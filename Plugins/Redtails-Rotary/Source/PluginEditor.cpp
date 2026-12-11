#include "PluginEditor.h"

void RedtailsRotaryEditor::RotaryLookAndFeel::drawRotarySlider(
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

    // Outer track arc
    juce::Path trackArc;
    trackArc.addCentredArc(centre.x, centre.y, radius - arcWidth, radius - arcWidth,
                           0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(theme.controlTrack);
    g.strokePath(trackArc, juce::PathStrokeType(arcWidth, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

    // Active Crimson Rose value arc
    juce::Path valueArc;
    valueArc.addCentredArc(centre.x, centre.y, radius - arcWidth, radius - arcWidth,
                           0.0f, rotaryStartAngle, angle, true);
    g.setColour(theme.accent);
    g.strokePath(valueArc, juce::PathStrokeType(arcWidth, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

    // Classic dark mahogany/bakelite cap
    const float capRadius = radius - arcWidth * 2.2f;
    juce::ColourGradient capGrad(juce::Colour(0xff2b1f23), centre.x, centre.y - capRadius,
                                 juce::Colour(0xff161012), centre.x, centre.y + capRadius, false);
    g.setGradientFill(capGrad);
    g.fillEllipse(centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);

    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.drawEllipse(centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f, 1.0f);

    // Indicator pointer line
    juce::Path pointer;
    const float pointerLen = capRadius * 0.72f;
    pointer.addRoundedRectangle(-1.4f, -capRadius + 3.0f, 2.8f, pointerLen * 0.55f, 1.2f);
    g.setColour(theme.textPrimary);
    g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
}

void RedtailsRotaryEditor::RotaryBeatScope::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xff100b0d));
    g.fillRoundedRectangle(bounds, 6.0f);

    const float w    = bounds.getWidth();
    const float h    = bounds.getHeight();
    const float midY = bounds.getCentreY();

    // Center zero-crossing reference line
    g.setColour(juce::Colours::white.withAlpha(0.06f));
    g.drawHorizontalLine(static_cast<int>(midY), bounds.getX() + 4.0f, bounds.getRight() - 4.0f);

    std::array<float, RedtailsRotaryProcessor::kScopePoints> hornHist {};
    std::array<float, RedtailsRotaryProcessor::kScopePoints> drumHist {};
    std::array<float, RedtailsRotaryProcessor::kScopePoints> beatHist {};
    processor.copyScopeHistory(hornHist, drumHist, beatHist);

    const float stepX = w / static_cast<float>(RedtailsRotaryProcessor::kScopePoints - 1);
    const float amp   = (h - 16.0f) * 0.5f;

    // 1. Combined Dual-Rotor AM/Doppler Beat Envelope (filled ribbon around center)
    juce::Path beatFill;
    beatFill.startNewSubPath(bounds.getX(), midY);
    for (int i = 0; i < RedtailsRotaryProcessor::kScopePoints; ++i)
    {
        const float px   = bounds.getX() + static_cast<float>(i) * stepX;
        const float dev  = (beatHist[static_cast<size_t>(i)] - 0.5f) * 2.0f;
        const float py   = midY - dev * amp;
        beatFill.lineTo(px, py);
    }
    for (int i = RedtailsRotaryProcessor::kScopePoints - 1; i >= 0; --i)
    {
        const float px   = bounds.getX() + static_cast<float>(i) * stepX;
        const float dev  = (beatHist[static_cast<size_t>(i)] - 0.5f) * 2.0f;
        const float py   = midY + dev * amp * 0.65f;
        beatFill.lineTo(px, py);
    }
    beatFill.closeSubPath();

    g.setColour(theme.accent.withAlpha(0.16f));
    g.fillPath(beatFill);

    // 2. Heavy Bass Drum Rotor Trace (subtle warm amber-rose line)
    juce::Path drumPath;
    for (int i = 0; i < RedtailsRotaryProcessor::kScopePoints; ++i)
    {
        const float px  = bounds.getX() + static_cast<float>(i) * stepX;
        const float dev = (drumHist[static_cast<size_t>(i)] - 0.5f) * 2.0f;
        const float py  = midY - dev * (amp * 0.72f);
        if (i == 0)
            drumPath.startNewSubPath(px, py);
        else
            drumPath.lineTo(px, py);
    }
    g.setColour(juce::Colour(0xfffb7185).withAlpha(0.45f));
    g.strokePath(drumPath, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

    // 3. Fast Treble Horn Rotor Trace (crisp Crimson Rose line)
    juce::Path hornPath;
    for (int i = 0; i < RedtailsRotaryProcessor::kScopePoints; ++i)
    {
        const float px  = bounds.getX() + static_cast<float>(i) * stepX;
        const float dev = (hornHist[static_cast<size_t>(i)] - 0.5f) * 2.0f;
        const float py  = midY - dev * amp;
        if (i == 0)
            hornPath.startNewSubPath(px, py);
        else
            hornPath.lineTo(px, py);
    }

    g.setColour(theme.accent.withAlpha(0.24f));
    g.strokePath(hornPath, juce::PathStrokeType(4.2f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

    g.setColour(theme.accent);
    g.strokePath(hornPath, juce::PathStrokeType(1.9f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

    // Telemetry badge (live Horn & Drum rotor speeds in Hz)
    const float hornHz = processor.getCurrentHornHz();
    const float drumHz = processor.getCurrentDrumHz();
    const bool braked  = processor.isBrakeEngaged();

    juce::String badge = braked
                             ? "BRAKED  |  HORN " + juce::String(hornHz, 2) + " Hz  |  DRUM " + juce::String(drumHz, 2) + " Hz"
                             : "HORN " + juce::String(hornHz, 2) + " Hz  |  DRUM " + juce::String(drumHz, 2) + " Hz";

    g.setColour(braked ? theme.accent : theme.textSecondary);
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText(badge, bounds.reduced(10.0f, 6.0f), juce::Justification::topRight);

    g.setColour(theme.accent.withAlpha(0.25f));
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
}

RedtailsRotaryEditor::RedtailsRotaryEditor(RedtailsRotaryProcessor& p)
    : AudioProcessorEditor(&p),
      processorRef(p),
      theme(redtails::theme::getRotaryTheme()),
      lookAndFeel(theme),
      beatScope(p, theme)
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
    configureKnob(speedSlider, true);
    configureKnob(hornDrumSlider, true);
    configureKnob(mixSlider, true);

    configureLabel(speedLabel, "SPEED", 12.0f);
    configureLabel(hornDrumLabel, "HORN / DRUM", 12.0f);
    configureLabel(mixLabel, "MIX", 12.0f);

    choraleLegendLabel.setText("CHORALE", juce::dontSendNotification);
    choraleLegendLabel.setJustificationType(juce::Justification::centredLeft);
    choraleLegendLabel.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    choraleLegendLabel.setColour(juce::Label::textColourId, theme.textSecondary);
    addAndMakeVisible(choraleLegendLabel);

    tremoloLegendLabel.setText("TREMOLO", juce::dontSendNotification);
    tremoloLegendLabel.setJustificationType(juce::Justification::centredRight);
    tremoloLegendLabel.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    tremoloLegendLabel.setColour(juce::Label::textColourId, theme.accent);
    addAndMakeVisible(tremoloLegendLabel);

    speedAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "speed", speedSlider);
    hornDrumAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "horn_drum", hornDrumSlider);
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "mix", mixSlider);

    // Dual-Rotor Beat Visualizer
    addAndMakeVisible(beatScope);

    // Drawer Toggle Button
    drawerToggleButton.setColour(juce::TextButton::buttonColourId, theme.controlTrack);
    drawerToggleButton.setColour(juce::TextButton::textColourOffId, theme.textPrimary);
    drawerToggleButton.onClick = [this] { toggleDrawer(); };
    addAndMakeVisible(drawerToggleButton);

    // Slide-Out Drawer Controls: BRAKE / RAMP, TUBE DRIVE, MIC SPREAD, CROSSOVER
    configureKnob(brakeRampSlider, false);
    configureKnob(tubeDriveSlider, false);
    configureKnob(micSpreadSlider, false);
    configureKnob(crossoverSlider, false);
    brakeRampSlider.setVisible(false);
    tubeDriveSlider.setVisible(false);
    micSpreadSlider.setVisible(false);
    crossoverSlider.setVisible(false);

    configureLabel(brakeRampLabel, "BRAKE / RAMP", 10.0f);
    configureLabel(tubeDriveLabel, "TUBE DRIVE", 10.0f);
    configureLabel(micSpreadLabel, "MIC SPREAD", 10.0f);
    configureLabel(crossoverLabel, "CROSSOVER", 10.0f);
    brakeRampLabel.setVisible(false);
    tubeDriveLabel.setVisible(false);
    micSpreadLabel.setVisible(false);
    crossoverLabel.setVisible(false);

    brakeRampAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "brake_ramp", brakeRampSlider);
    tubeDriveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "tube_drive", tubeDriveSlider);
    micSpreadAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "mic_spread", micSpreadSlider);
    crossoverAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "crossover", crossoverSlider);

    setSize(kBaseWidth, kCollapsedHeight);
    startTimerHz(60);
}

RedtailsRotaryEditor::~RedtailsRotaryEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void RedtailsRotaryEditor::toggleDrawer()
{
    drawerOpen = !drawerOpen;
    drawerToggleButton.setButtonText(drawerOpen ? "HIDE CABINET" : "CABINET");
}

void RedtailsRotaryEditor::updateWindowBounds()
{
    const int targetHeight = kCollapsedHeight + static_cast<int>(std::round(drawerProgress * kDrawerHeight));
    if (getHeight() != targetHeight)
        setSize(kBaseWidth, targetHeight);
}

void RedtailsRotaryEditor::timerCallback()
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

    beatScope.repaint();
}

void RedtailsRotaryEditor::paint(juce::Graphics& g)
{
    g.fillAll(theme.chassisBg);

    const auto fullBounds = getLocalBounds().toFloat();
    const auto leftCheek  = fullBounds.withWidth(static_cast<float>(kEndcheekWidth));
    const auto rightCheek = fullBounds.withLeft(fullBounds.getRight() - static_cast<float>(kEndcheekWidth));

    // Procedural Walnut Wood endcheeks (classic Leslie cabinet look)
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
    g.drawText("REDTAILS ROTARY", headerArea.reduced(14.0f, 0.0f), juce::Justification::centredLeft);

    g.setColour(theme.textSecondary);
    g.setFont(juce::FontOptions(10.0f, juce::Font::plain));
    g.drawText("DUAL-ROTOR LESLIE CABINET", headerArea.reduced(14.0f, 0.0f), juce::Justification::centredRight);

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

void RedtailsRotaryEditor::resized()
{
    auto area = getLocalBounds().reduced(kEndcheekWidth, 0);
    area.removeFromTop(42); // Header

    // Dual-Rotor Beat Visualizer
    auto visBounds = area.removeFromTop(104).reduced(14, 10);
    beatScope.setBounds(visBounds);

    // Primary 3-Knob Deck: SPEED | HORN / DRUM | MIX
    auto deckArea = area.removeFromTop(164).reduced(18, 4);
    const int colW = deckArea.getWidth() / 3;

    auto col1 = deckArea.removeFromLeft(colW);
    auto col2 = deckArea.removeFromLeft(colW);
    auto col3 = deckArea;

    speedLabel.setBounds(col1.removeFromTop(20));
    auto legendRow = col1.removeFromBottom(12).reduced(12, 0);
    choraleLegendLabel.setBounds(legendRow.removeFromLeft(legendRow.getWidth() / 2));
    tremoloLegendLabel.setBounds(legendRow);
    speedSlider.setBounds(col1.reduced(14, 0));

    hornDrumLabel.setBounds(col2.removeFromTop(20));
    col2.removeFromBottom(12);
    hornDrumSlider.setBounds(col2.reduced(14, 0));

    mixLabel.setBounds(col3.removeFromTop(20));
    col3.removeFromBottom(12);
    mixSlider.setBounds(col3.reduced(14, 0));

    // Footer bar with drawer toggle
    auto footerArea = getLocalBounds()
                          .reduced(kEndcheekWidth, 0)
                          .withTop(kCollapsedHeight - 34)
                          .withHeight(28)
                          .reduced(14, 0);
    drawerToggleButton.setBounds(footerArea.removeFromRight(124));

    // Slide-Out Drawer (4 columns: BRAKE / RAMP | TUBE DRIVE | MIC SPREAD | CROSSOVER)
    const bool showDrawer = drawerProgress > 0.05f;
    auto drawerArea = getLocalBounds()
                          .reduced(kEndcheekWidth, 0)
                          .withTop(kCollapsedHeight + 10)
                          .withHeight(kDrawerHeight - 18)
                          .reduced(14, 0);

    const int dColW = drawerArea.getWidth() / 4;
    auto dCol1 = drawerArea.removeFromLeft(dColW).reduced(4, 0);
    auto dCol2 = drawerArea.removeFromLeft(dColW).reduced(4, 0);
    auto dCol3 = drawerArea.removeFromLeft(dColW).reduced(4, 0);
    auto dCol4 = drawerArea.reduced(4, 0);

    brakeRampLabel.setVisible(showDrawer);
    brakeRampSlider.setVisible(showDrawer);
    brakeRampLabel.setBounds(dCol1.removeFromTop(16));
    brakeRampSlider.setBounds(dCol1);

    tubeDriveLabel.setVisible(showDrawer);
    tubeDriveSlider.setVisible(showDrawer);
    tubeDriveLabel.setBounds(dCol2.removeFromTop(16));
    tubeDriveSlider.setBounds(dCol2);

    micSpreadLabel.setVisible(showDrawer);
    micSpreadSlider.setVisible(showDrawer);
    micSpreadLabel.setBounds(dCol3.removeFromTop(16));
    micSpreadSlider.setBounds(dCol3);

    crossoverLabel.setVisible(showDrawer);
    crossoverSlider.setVisible(showDrawer);
    crossoverLabel.setBounds(dCol4.removeFromTop(16));
    crossoverSlider.setBounds(dCol4);
}
