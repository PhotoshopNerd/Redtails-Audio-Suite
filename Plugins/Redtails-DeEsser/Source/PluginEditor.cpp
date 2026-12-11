#include "PluginEditor.h"

void RedtailsDeEsserEditor::DeEsserLookAndFeel::drawRotarySlider(
    juce::Graphics& g,
    int x, int y, int width, int height,
    float sliderPos,
    float rotaryStartAngle,
    float rotaryEndAngle,
    juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
    const float radius   = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre    = bounds.getCentre();
    const float angle    = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const float arcWidth = radius > 34.0f ? 4.5f : 3.0f;

    // Outer track arc
    juce::Path trackArc;
    trackArc.addCentredArc(centre.x, centre.y, radius - arcWidth, radius - arcWidth,
                           0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(theme.controlTrack);
    g.strokePath(trackArc, juce::PathStrokeType(arcWidth, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

    // Macro ghost ring for drawer pick-up controls
    if (slider.getProperties().contains("macroGhostNorm"))
    {
        const float ghostNorm  = static_cast<float>(slider.getProperties()["macroGhostNorm"]);
        const float ghostAngle = rotaryStartAngle + ghostNorm * (rotaryEndAngle - rotaryStartAngle);
        juce::Path ghostArc;
        ghostArc.addCentredArc(centre.x, centre.y, radius - arcWidth, radius - arcWidth,
                               0.0f, rotaryStartAngle, ghostAngle, true);
        g.setColour(theme.accent.withAlpha(0.32f));
        g.strokePath(ghostArc, juce::PathStrokeType(arcWidth, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));
    }

    // Active Electric Lavender arc
    juce::Path valueArc;
    valueArc.addCentredArc(centre.x, centre.y, radius - arcWidth, radius - arcWidth,
                           0.0f, rotaryStartAngle, angle, true);
    const bool isOverridden = slider.getProperties().getWithDefault("isOverridden", false);
    g.setColour(isOverridden ? juce::Colour(0xfffbbf24) : theme.accent);
    g.strokePath(valueArc, juce::PathStrokeType(arcWidth, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

    // Machined anodized cap
    const float capRadius = radius - arcWidth * 2.2f;
    juce::ColourGradient capGrad(juce::Colour(0xff252233), centre.x, centre.y - capRadius,
                                 juce::Colour(0xff14121c), centre.x, centre.y + capRadius, false);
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

RedtailsDeEsserEditor::RedtailsDeEsserEditor(RedtailsDeEsserProcessor& p)
    : AudioProcessorEditor(&p),
      processorRef(p),
      theme(redtails::theme::getDeEsserTheme()),
      lookAndFeel(theme)
{
    setLookAndFeel(&lookAndFeel);

    auto configureKnob = [this](juce::Slider& s, bool isPrimary)
    {
        s.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, isPrimary ? 76 : 62, 16);
        s.setColour(juce::Slider::textBoxTextColourId, theme.textSecondary);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible(s);
    };

    configureKnob(macroSibilanceSlider, true);
    configureKnob(mixSlider, true);

    macroSibilanceLabel.setText("SIBILANCE CONTROL", juce::dontSendNotification);
    macroSibilanceLabel.setJustificationType(juce::Justification::centred);
    macroSibilanceLabel.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    macroSibilanceLabel.setColour(juce::Label::textColourId, theme.textPrimary);
    addAndMakeVisible(macroSibilanceLabel);

    mixLabel.setText("DRY / WET", juce::dontSendNotification);
    mixLabel.setJustificationType(juce::Justification::centred);
    mixLabel.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    mixLabel.setColour(juce::Label::textColourId, theme.textPrimary);
    addAndMakeVisible(mixLabel);

    gentleLegendLabel.setText("GENTLE POLISH", juce::dontSendNotification);
    gentleLegendLabel.setJustificationType(juce::Justification::centredLeft);
    gentleLegendLabel.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    gentleLegendLabel.setColour(juce::Label::textColourId, theme.textSecondary);
    addAndMakeVisible(gentleLegendLabel);

    crispLegendLabel.setText("CRISP TAME", juce::dontSendNotification);
    crispLegendLabel.setJustificationType(juce::Justification::centredRight);
    crispLegendLabel.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    crispLegendLabel.setColour(juce::Label::textColourId, theme.accent);
    addAndMakeVisible(crispLegendLabel);

    macroSibilanceAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "macro_sibilance", macroSibilanceSlider);
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processorRef.getAPVTS(), "mix", mixSlider);

    // Unipolar Gain Reduction DynamicsScopeVisualizer
    auto& vis = processorRef.getVisualizer();
    vis.setAccentColour(theme.accent);
    vis.setBipolarDeltaMode(false);
    addAndMakeVisible(vis);

    // Drawer Toggle & Re-Lock buttons
    drawerToggleButton.setColour(juce::TextButton::buttonColourId, theme.controlTrack);
    drawerToggleButton.setColour(juce::TextButton::textColourOffId, theme.textPrimary);
    drawerToggleButton.onClick = [this] { toggleDrawer(); };
    addAndMakeVisible(drawerToggleButton);

    relockMacroButton.setColour(juce::TextButton::buttonColourId, theme.accent.withAlpha(0.25f));
    relockMacroButton.setColour(juce::TextButton::textColourOffId, theme.accent);
    relockMacroButton.onClick = [this] { processorRef.resetAllMacroOverrides(); };
    addChildComponent(relockMacroButton);

    // 8 Slide-Out Drawer Targets
    const auto& ids    = RedtailsDeEsserProcessor::getTargetParamIDs();
    const auto& labels = RedtailsDeEsserProcessor::getTargetLabels();

    for (int i = 0; i < RedtailsDeEsserProcessor::kNumMacroTargets; ++i)
    {
        const size_t idx = static_cast<size_t>(i);
        configureKnob(targetSliders[idx], false);
        targetSliders[idx].setVisible(false);

        targetLabels[idx].setText(labels[idx], juce::dontSendNotification);
        targetLabels[idx].setJustificationType(juce::Justification::centred);
        targetLabels[idx].setFont(juce::FontOptions(10.0f, juce::Font::bold));
        targetLabels[idx].setColour(juce::Label::textColourId, theme.textSecondary);
        addChildComponent(targetLabels[idx]);

        targetAttachments[idx] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processorRef.getAPVTS(), ids[idx], targetSliders[idx]);
    }

    setSize(kBaseWidth, kCollapsedHeight);
    startTimerHz(60);
}

RedtailsDeEsserEditor::~RedtailsDeEsserEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void RedtailsDeEsserEditor::toggleDrawer()
{
    drawerOpen = !drawerOpen;
    drawerToggleButton.setButtonText(drawerOpen ? "HIDE TARGETS" : "MACRO TARGETS");
}

void RedtailsDeEsserEditor::updateWindowBounds()
{
    const int targetHeight = kCollapsedHeight + static_cast<int>(std::round(drawerProgress * kDrawerHeight));
    if (getHeight() != targetHeight)
        setSize(kBaseWidth, targetHeight);
}

void RedtailsDeEsserEditor::timerCallback()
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

    bool anyOverridden = false;
    const auto& ids = RedtailsDeEsserProcessor::getTargetParamIDs();

    for (int i = 0; i < RedtailsDeEsserProcessor::kNumMacroTargets; ++i)
    {
        const size_t idx = static_cast<size_t>(i);
        const bool overridden = processorRef.isTargetOverridden(i);
        anyOverridden = anyOverridden || overridden;

        if (auto* param = processorRef.getAPVTS().getParameter(ids[idx]))
        {
            const float ghostNorm = param->convertTo0to1(processorRef.getMacroComputedValue(i));
            targetSliders[idx].getProperties().set("macroGhostNorm", ghostNorm);
        }
        targetSliders[idx].getProperties().set("isOverridden", overridden);
        if (drawerProgress > 0.05f)
            targetSliders[idx].repaint();
    }

    relockMacroButton.setVisible(drawerProgress > 0.5f && anyOverridden);
}

void RedtailsDeEsserEditor::paint(juce::Graphics& g)
{
    g.fillAll(theme.chassisBg);

    const auto fullBounds = getLocalBounds().toFloat();
    const auto leftCheek  = fullBounds.withWidth(static_cast<float>(kEndcheekWidth));
    const auto rightCheek = fullBounds.withLeft(fullBounds.getRight() - static_cast<float>(kEndcheekWidth));

    // Procedural Anodized Slate endcheeks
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
    g.drawText("REDTAILS DE-ESSER", headerArea.reduced(14.0f, 0.0f), juce::Justification::centredLeft);

    g.setColour(theme.textSecondary);
    g.setFont(juce::FontOptions(10.0f, juce::Font::plain));
    g.drawText("SPLIT-BAND SIBILANCE CONTROLLER", headerArea.reduced(14.0f, 0.0f), juce::Justification::centredRight);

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

void RedtailsDeEsserEditor::resized()
{
    auto area = getLocalBounds().reduced(kEndcheekWidth, 0);
    area.removeFromTop(42); // Header

    // Unipolar GR DynamicsScopeVisualizer
    auto visBounds = area.removeFromTop(104).reduced(14, 10);
    processorRef.getVisualizer().setBounds(visBounds);

    // Primary 2-Knob Deck
    auto deckArea = area.removeFromTop(168).reduced(24, 4);
    const int halfW = deckArea.getWidth() / 2;

    auto leftCol  = deckArea.removeFromLeft(halfW);
    auto rightCol = deckArea;

    macroSibilanceLabel.setBounds(leftCol.removeFromTop(20));
    auto legendRow = leftCol.removeFromBottom(14).reduced(16, 0);
    gentleLegendLabel.setBounds(legendRow.removeFromLeft(legendRow.getWidth() / 2));
    crispLegendLabel.setBounds(legendRow);
    macroSibilanceSlider.setBounds(leftCol.reduced(24, 0));

    mixLabel.setBounds(rightCol.removeFromTop(20));
    rightCol.removeFromBottom(14);
    mixSlider.setBounds(rightCol.reduced(24, 0));

    // Bottom footer bar with drawer toggle
    auto footerArea = getLocalBounds()
                          .reduced(kEndcheekWidth, 0)
                          .withTop(kCollapsedHeight - 34)
                          .withHeight(28)
                          .reduced(14, 0);
    drawerToggleButton.setBounds(footerArea.removeFromRight(124));
    relockMacroButton.setBounds(footerArea.removeFromRight(76).reduced(4, 0));

    // Slide-Out Drawer Grid (2 rows x 4 columns)
    const bool showDrawer = drawerProgress > 0.05f;
    auto drawerArea = getLocalBounds()
                          .reduced(kEndcheekWidth, 0)
                          .withTop(kCollapsedHeight + 8)
                          .withHeight(kDrawerHeight - 14)
                          .reduced(12, 0);

    const int colW = drawerArea.getWidth() / 4;
    const int rowH = drawerArea.getHeight() / 2;

    for (int i = 0; i < RedtailsDeEsserProcessor::kNumMacroTargets; ++i)
    {
        const size_t idx = static_cast<size_t>(i);
        const int row = i / 4;
        const int col = i % 4;

        auto cell = juce::Rectangle<int>(drawerArea.getX() + col * colW,
                                         drawerArea.getY() + row * rowH,
                                         colW, rowH).reduced(4, 2);

        targetLabels[idx].setVisible(showDrawer);
        targetSliders[idx].setVisible(showDrawer);

        targetLabels[idx].setBounds(cell.removeFromTop(14));
        targetSliders[idx].setBounds(cell);
    }
}
