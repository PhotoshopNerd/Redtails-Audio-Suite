#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>

namespace SingleSuite {

// Lock-free SPSC ring buffer for pushing audio/envelope telemetry to the UI
class VisualizerFIFO {
public:
    static constexpr int kCapacity = 256;

    void push(float value) noexcept {
        const int w = writeIndex.load(std::memory_order_relaxed);
        buffer[static_cast<size_t>(w)] = value;
        writeIndex.store((w + 1) & (kCapacity - 1), std::memory_order_release);
    }

    bool pop(float& value) noexcept {
        const int r = readIndex.load(std::memory_order_relaxed);
        if (r == writeIndex.load(std::memory_order_acquire))
            return false;
        value = buffer[static_cast<size_t>(r)];
        readIndex.store((r + 1) & (kCapacity - 1), std::memory_order_release);
        return true;
    }

private:
    std::array<float, kCapacity> buffer{};
    std::atomic<int> writeIndex{ 0 };
    std::atomic<int> readIndex{ 0 };
};

// Reusable scrolling wave / envelope visualizer (used by Tremolo, Vibrato, Comp, etc.)
class WaveScopeVisualizer : public juce::Component, private juce::Timer {
public:
    WaveScopeVisualizer(VisualizerFIFO& audioFifo, VisualizerFIFO& modFifo, juce::Colour accent)
        : audioSource(audioFifo), modSource(modFifo), accentColour(accent) {
        audioHistory.fill(0.0f);
        modHistory.fill(1.0f);
        startTimerHz(45);
    }

    ~WaveScopeVisualizer() override { stopTimer(); }

    void paint(juce::Graphics& g) override {
        const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(juce::Colour(0xff101217));
        g.fillRoundedRectangle(bounds, 8.0f);

        // Subtle grid
        g.setColour(juce::Colour(0xff232732));
        g.drawHorizontalLine(static_cast<int>(bounds.getCentreY()), bounds.getX() + 6.0f, bounds.getRight() - 6.0f);
        g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

        const float w = bounds.getWidth() - 12.0f;
        const float h = bounds.getHeight() - 16.0f;
        const float x0 = bounds.getX() + 6.0f;
        const float yMid = bounds.getCentreY();

        // Draw audio amplitude envelope fill
        juce::Path envPath;
        envPath.startNewSubPath(x0, yMid);
        for (int i = 0; i < kHistorySize; ++i) {
            const int idx = (head + i) % kHistorySize;
            const float x = x0 + (static_cast<float>(i) / static_cast<float>(kHistorySize - 1)) * w;
            const float amp = std::clamp(audioHistory[static_cast<size_t>(idx)], 0.0f, 1.0f) * (h * 0.45f);
            envPath.lineTo(x, yMid - amp);
        }
        for (int i = kHistorySize - 1; i >= 0; --i) {
            const int idx = (head + i) % kHistorySize;
            const float x = x0 + (static_cast<float>(i) / static_cast<float>(kHistorySize - 1)) * w;
            const float amp = std::clamp(audioHistory[static_cast<size_t>(idx)], 0.0f, 1.0f) * (h * 0.45f);
            envPath.lineTo(x, yMid + amp);
        }
        envPath.closeSubPath();
        g.setColour(accentColour.withAlpha(0.22f));
        g.fillPath(envPath);

        // Draw modulation / gain curve overlay
        juce::Path modPath;
        for (int i = 0; i < kHistorySize; ++i) {
            const int idx = (head + i) % kHistorySize;
            const float x = x0 + (static_cast<float>(i) / static_cast<float>(kHistorySize - 1)) * w;
            const float m = std::clamp(modHistory[static_cast<size_t>(idx)], 0.0f, 1.0f);
            const float y = bounds.getBottom() - 8.0f - m * h;
            if (i == 0) modPath.startNewSubPath(x, y);
            else        modPath.lineTo(x, y);
        }
        g.setColour(accentColour.brighter(0.2f));
        g.strokePath(modPath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    static constexpr int kHistorySize = 128;

    void timerCallback() override {
        float val = 0.0f;
        bool updated = false;
        while (audioSource.pop(val)) {
            audioHistory[static_cast<size_t>(head)] = val;
            updated = true;
        }
        float mVal = 1.0f;
        while (modSource.pop(mVal)) {
            modHistory[static_cast<size_t>(head)] = mVal;
            updated = true;
        }
        if (updated) {
            head = (head + 1) % kHistorySize;
            repaint();
        }
    }

    VisualizerFIFO& audioSource;
    VisualizerFIFO& modSource;
    juce::Colour accentColour;
    std::array<float, kHistorySize> audioHistory{};
    std::array<float, kHistorySize> modHistory{};
    int head = 0;
};

} // namespace SingleSuite
