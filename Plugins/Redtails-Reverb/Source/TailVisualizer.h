#pragma once
#include <JuceHeader.h>
#include "UI/SingleSuiteVisualizers.h"
#include <array>
#include <cmath>
#include <algorithm>

class ReverbTailVisualizer : public juce::Component, private juce::Timer {
public:
    ReverbTailVisualizer(SingleSuite::VisualizerFIFO& wetAudioFifo,
                         juce::AudioProcessorValueTreeState& state,
                         juce::Colour accent)
        : wetSource(wetAudioFifo),
          apvts(state),
          accentColour(accent)
    {
        history.fill(0.0f);
        startTimerHz(45);
    }

    ~ReverbTailVisualizer() override { stopTimer(); }

    void paint(juce::Graphics& g) override {
        const auto bounds = getLocalBounds().toFloat().reduced(1.0f);

        // Dark OLED display surface matching Phase 2 suite visualizers
        g.setColour(juce::Colour(0xff0f1116));
        g.fillRoundedRectangle(bounds, 8.0f);

        const float x0   = bounds.getX() + 8.0f;
        const float w    = bounds.getWidth() - 16.0f;
        const float topY = bounds.getY() + 8.0f;
        const float botY = bounds.getBottom() - 8.0f;
        const float h    = botY - topY;

        // Subtle horizontal & vertical grid lines
        g.setColour(juce::Colour(0xff1e232d));
        for (int i = 1; i <= 3; ++i) {
            const float gy = topY + h * (static_cast<float>(i) / 4.0f);
            g.drawHorizontalLine(static_cast<int>(gy), x0, x0 + w);
        }
        for (int i = 1; i <= 5; ++i) {
            const float gx = x0 + w * (static_cast<float>(i) / 6.0f);
            g.drawVerticalLine(static_cast<int>(gx), topY, botY);
        }

        const juce::Rectangle<float> plot(x0, topY, w, h);
        drawTheoreticalEnvelope(g, plot);
        drawLiveTailTrace(g, plot);

        // Suite outer frame border
        g.setColour(juce::Colour(0xff262b36));
        g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

        // Status badges matching DynamicsScopeVisualizer typography
        const float macro = apvts.getRawParameterValue("macro")->load();
        const float decay = apvts.getRawParameterValue("decay")->load();

        juce::String character;
        if (macro < 0.25f)      character = "SMALL & BRIGHT";
        else if (macro < 0.55f) character = "STUDIO ROOM";
        else if (macro < 0.80f) character = "CONCERT HALL";
        else                    character = "CATHEDRAL";

        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.setColour(juce::Colour(0xff94a3b8).withAlpha(0.75f));
        g.drawText(character, bounds.reduced(10.0f, 5.0f), juce::Justification::topLeft);

        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.setColour(accentColour.brighter(0.3f));
        g.drawText(juce::String(decay, 2) + " s RT60", bounds.reduced(10.0f, 5.0f), juce::Justification::topRight);
    }

private:
    void timerCallback() override {
        float peak = 0.0f;
        float val  = 0.0f;
        bool hasSamples = false;

        while (wetSource.pop(val)) {
            peak = std::max(peak, val);
            hasSamples = true;
        }

        constexpr float kMinDb = -54.0f;
        constexpr float kMaxDb = -3.0f;

        if (hasSamples) {
            const float db = juce::Decibels::gainToDecibels(peak, kMinDb);
            const float norm = std::clamp((db - kMinDb) / (kMaxDb - kMinDb), 0.0f, 1.0f);
            smoothedLevel = (norm > smoothedLevel) ? (0.68f * norm + 0.32f * smoothedLevel)
                                                   : (0.14f * norm + 0.86f * smoothedLevel);
        } else {
            smoothedLevel *= 0.88f;
        }

        history[static_cast<size_t>(head)] = smoothedLevel;
        head = (head + 1) % kHistorySize;
        repaint();
    }

    void drawTheoreticalEnvelope(juce::Graphics& g, juce::Rectangle<float> plot) const {
        const float preMs = apvts.getRawParameterValue("preDelay")->load();
        const float decay = apvts.getRawParameterValue("decay")->load();
        const float size  = apvts.getRawParameterValue("size")->load();

        const float preFrac = std::clamp(preMs / 250.0f, 0.0f, 1.0f) * 0.16f;
        const float startX  = plot.getX() + plot.getWidth() * preFrac;
        const float tailW   = plot.getRight() - startX;

        juce::Path curve;
        curve.startNewSubPath(startX, plot.getBottom());

        constexpr int kPoints = 96;
        const float effDecay = std::max(0.15f, decay * (0.75f + 0.25f * size));

        for (int i = 0; i <= kPoints; ++i) {
            const float u    = static_cast<float>(i) / static_cast<float>(kPoints);
            const float tSec = u * 6.0f;
            const float amp  = 0.88f * std::pow(10.0f, -1.8f * tSec / effDecay);

            const float px = startX + u * tailW;
            const float py = plot.getBottom() - amp * plot.getHeight() * 0.80f;
            curve.lineTo(px, py);
        }

        juce::Path fillPath(curve);
        fillPath.lineTo(plot.getRight(), plot.getBottom());
        fillPath.closeSubPath();

        g.setColour(juce::Colour(0xff94a3b8).withAlpha(0.10f));
        g.fillPath(fillPath);

        g.setColour(juce::Colour(0xff94a3b8).withAlpha(0.35f));
        g.strokePath(curve, juce::PathStrokeType(1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawLiveTailTrace(juce::Graphics& g, juce::Rectangle<float> plot) const {
        juce::Path trace;
        for (int i = 0; i < kHistorySize; ++i) {
            const int idx     = (head + i) % kHistorySize;
            const float normX = static_cast<float>(i) / static_cast<float>(kHistorySize - 1);
            const float val   = std::clamp(history[static_cast<size_t>(idx)], 0.0f, 1.0f);
            const float px    = plot.getX() + normX * plot.getWidth();
            const float py    = plot.getBottom() - val * plot.getHeight() * 0.88f;

            if (i == 0) trace.startNewSubPath(px, py);
            else        trace.lineTo(px, py);
        }

        juce::Path fill(trace);
        fill.lineTo(plot.getRight(), plot.getBottom());
        fill.lineTo(plot.getX(), plot.getBottom());
        fill.closeSubPath();

        g.setColour(accentColour.withAlpha(0.24f));
        g.fillPath(fill);

        g.setColour(accentColour.brighter(0.25f));
        g.strokePath(trace, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    static constexpr int kHistorySize = 128;
    SingleSuite::VisualizerFIFO& wetSource;
    juce::AudioProcessorValueTreeState& apvts;
    juce::Colour accentColour;

    std::array<float, kHistorySize> history{};
    int head = 0;
    float smoothedLevel = 0.0f;
};
