#pragma once
#include <JuceHeader.h>
#include <array>
#include <memory>
#include "SingleSuiteLookAndFeel.h"
#include "SingleSuiteVisualizers.h"
#include "../DSP/MacroController.h"

namespace SingleSuite {

template <typename ProcessorType, size_t NumTargets>
class MacroDrawerEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    MacroDrawerEditor(ProcessorType& p,
                      PluginTheme theme,
                      const juce::String& macroTitle,
                      const juce::String& leftEndpoint,
                      const juce::String& rightEndpoint,
                      bool bipolarVisualizer = false,
                      bool showMixKnob = true)
        : AudioProcessorEditor(&p),
          processor(p),
          lookAndFeel(theme),
          visualizer(p.getEnvFIFO(), p.getGrFIFO(), theme.accentColor, bipolarVisualizer),
          hasMixKnob(showMixKnob && (p.apvts.getParameter("mix") != nullptr))
    {
        setLookAndFeel(&lookAndFeel);
        addAndMakeVisible(visualizer);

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

        macroTitleLabel.setText(macroTitle, juce::dontSendNotification);
        macroTitleLabel.setJustificationType(juce::Justification::centred);
        macroTitleLabel.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        addAndMakeVisible(macroTitleLabel);

        leftEndpointLabel.setText(leftEndpoint, juce::dontSendNotification);
        leftEndpointLabel.setJustificationType(juce::Justification::centredLeft);
        leftEndpointLabel.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        leftEndpointLabel.setColour(juce::Label::textColourId, juce::Colour(0xff94a3b8));
        addAndMakeVisible(leftEndpointLabel);

        rightEndpointLabel.setText(rightEndpoint, juce::dontSendNotification);
        rightEndpointLabel.setJustificationType(juce::Justification::centredRight);
        rightEndpointLabel.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        rightEndpointLabel.setColour(juce::Label::textColourId, theme.accentColor.brighter(0.25f));
        addAndMakeVisible(rightEndpointLabel);

        // Optional Wet / Dry Mix Knob
        if (hasMixKnob) {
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
        }

        // Edit Drawer Toggle + Sync Button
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

        // Drawer individual parameter knobs
        const auto& specs = processor.getMacroController().getSpecs();
        for (size_t i = 0; i < NumTargets; ++i) {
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
        if (hasMixKnob)
            mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, "mix", mixSlider);
        drawerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "drawerOpen", editButton);

        updateDrawerVisibility();
        refreshOverrideHighlights();
        startTimerHz(20);
    }

    ~MacroDrawerEditor() override {
        stopTimer();
        setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override {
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

        const float innerLeft  = static_cast<float>(kEndcheekWidth + 14);
        const float innerRight = bounds.getWidth() - static_cast<float>(kEndcheekWidth + 14);

        // Subtle panel separator between Macro Hero and Mix knob
        if (hasMixKnob) {
            const float splitX = innerLeft + (innerRight - innerLeft) * 0.63f;
            g.setColour(juce::Colour(0xff262b36));
            g.drawVerticalLine(static_cast<int>(splitX), 152.0f, static_cast<float>(kCollapsedHeight - 16));
        }

        if (editButton.getToggleState()) {
            g.setColour(juce::Colour(0xff2c313d));
            g.drawHorizontalLine(kCollapsedHeight - 2, innerLeft, innerRight);
        }
    }

    void resized() override {
        auto inner = getLocalBounds().reduced(kEndcheekWidth + 14, 12);

        auto topBar = inner.removeFromTop(34);
        editButton.setBounds(topBar.removeFromRight(68).reduced(0, 4));

        inner.removeFromTop(8);
        visualizer.setBounds(inner.removeFromTop(84));
        inner.removeFromTop(12);

        // Primary knob section (Macro Hero + optional Dry/Wet Mix)
        auto mainRow = inner.removeFromTop(162);
        if (hasMixKnob) {
            auto macroCol = mainRow.removeFromLeft(static_cast<int>(mainRow.getWidth() * 0.63f));
            mainRow.removeFromLeft(8);
            auto mixCol = mainRow;

            macroTitleLabel.setBounds(macroCol.removeFromTop(18));
            auto endpointsRow = macroCol.removeFromBottom(16);
            leftEndpointLabel.setBounds(endpointsRow.removeFromLeft(endpointsRow.getWidth() / 2).reduced(6, 0));
            rightEndpointLabel.setBounds(endpointsRow.reduced(6, 0));
            macroSlider.setBounds(macroCol.reduced(24, 0));

            mixLabel.setBounds(mixCol.removeFromTop(18));
            mixCol.removeFromBottom(14);
            mixSlider.setBounds(mixCol.reduced(14, 6));
        } else {
            auto macroCol = mainRow.withSizeKeepingCentre(340, mainRow.getHeight());
            macroTitleLabel.setBounds(macroCol.removeFromTop(18));
            auto endpointsRow = macroCol.removeFromBottom(16);
            leftEndpointLabel.setBounds(endpointsRow.removeFromLeft(endpointsRow.getWidth() / 2).reduced(6, 0));
            rightEndpointLabel.setBounds(endpointsRow.reduced(6, 0));
            macroSlider.setBounds(macroCol.reduced(24, 0));
        }

        // Slide-out Edit Drawer
        if (editButton.getToggleState()) {
            inner.removeFromTop(14);
            auto drawerHeader = inner.removeFromTop(22);
            syncButton.setBounds(drawerHeader.removeFromRight(74));
            drawerHintLabel.setBounds(drawerHeader);

            inner.removeFromTop(6);

            const size_t topCount = (NumTargets + 1) / 2;
            const size_t botCount = NumTargets - topCount;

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

private:
    static constexpr int kWidth = 560;
    static constexpr int kCollapsedHeight = 322;
    static constexpr int kExpandedHeight = 532;
    static constexpr int kEndcheekWidth = 26;

    void updateDrawerVisibility() {
        const bool open = editButton.getToggleState();
        drawerHintLabel.setVisible(open);
        syncButton.setVisible(open);
        for (size_t i = 0; i < NumTargets; ++i) {
            drawerSliders[i].setVisible(open);
            drawerLabels[i].setVisible(open);
        }
        setSize(kWidth, open ? kExpandedHeight : kCollapsedHeight);
    }

    void refreshOverrideHighlights() {
        const auto& specs = processor.getMacroController().getSpecs();
        const auto& theme = lookAndFeel.getTheme();
        const bool anyOv = processor.getMacroController().hasAnyOverride();
        syncButton.setEnabled(anyOv);

        for (size_t i = 0; i < NumTargets; ++i) {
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

    void timerCallback() override {
        if (editButton.getToggleState())
            refreshOverrideHighlights();
    }

    ProcessorType& processor;
    SingleSuiteLookAndFeel lookAndFeel;
    DynamicsScopeVisualizer visualizer;
    const bool hasMixKnob;

    juce::Slider macroSlider;
    juce::Label macroTitleLabel;
    juce::Label leftEndpointLabel;
    juce::Label rightEndpointLabel;

    juce::Slider mixSlider;
    juce::Label mixLabel;

    juce::TextButton editButton { "EDIT" };
    juce::Label drawerHintLabel;
    juce::TextButton syncButton { "SYNC ALL" };

    std::array<juce::Slider, NumTargets> drawerSliders;
    std::array<juce::Label, NumTargets> drawerLabels;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> macroAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> drawerAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, NumTargets> drawerAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MacroDrawerEditor)
};

} // namespace SingleSuite
