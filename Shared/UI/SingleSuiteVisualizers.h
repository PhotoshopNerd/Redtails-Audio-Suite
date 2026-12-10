#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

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

// Scrolling wave / modulation visualizer (Tremolo, Vibrato, Chorus, Flanger, Phaser)
class WaveScopeVisualizer : public juce::Component, private juce::Timer {
public:
    WaveScopeVisualizer(VisualizerFIFO& audioFifo, VisualizerFIFO& modFifo, juce::Colour accent)
        : audioSource(audioFifo), modSource(modFifo), accentColour(accent) {
        audioHistory.fill(0.0f);
        modHistory.fill(0.5f);
        startTimerHz(45);
    }

    ~WaveScopeVisualizer() override { stopTimer(); }

    void paint(juce::Graphics& g) override {
        const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(juce::Colour(0xff101217));
        g.fillRoundedRectangle(bounds, 8.0f);

        g.setColour(juce::Colour(0xff232732));
        g.drawHorizontalLine(static_cast<int>(bounds.getCentreY()), bounds.getX() + 6.0f, bounds.getRight() - 6.0f);
        g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

        const float w = bounds.getWidth() - 12.0f;
        const float h = bounds.getHeight() - 16.0f;
        const float x0 = bounds.getX() + 6.0f;
        const float yMid = bounds.getCentreY();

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
        float mVal = 0.5f;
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

// Decaying echo tap bar visualizer (Delay & Echo)
class EchoTapVisualizer : public juce::Component, private juce::Timer {
public:
    EchoTapVisualizer(VisualizerFIFO& audioFifo,
                      std::atomic<float>& delayMsAtom,
                      std::atomic<float>& feedbackAtom,
                      std::atomic<bool>& pingPongAtom,
                      juce::Colour accent)
        : audioSource(audioFifo),
          delayMsRef(delayMsAtom),
          feedbackRef(feedbackAtom),
          pingPongRef(pingPongAtom),
          accentColour(accent) {
        startTimerHz(45);
    }

    ~EchoTapVisualizer() override { stopTimer(); }

    void paint(juce::Graphics& g) override {
        const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(juce::Colour(0xff101217));
        g.fillRoundedRectangle(bounds, 8.0f);

        g.setColour(juce::Colour(0xff232732));
        g.drawHorizontalLine(static_cast<int>(bounds.getCentreY()), bounds.getX() + 6.0f, bounds.getRight() - 6.0f);
        g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

        const float x0 = bounds.getX() + 14.0f;
        const float w  = bounds.getWidth() - 28.0f;
        const float yMid = bounds.getCentreY();
        const float maxHalfH = (bounds.getHeight() - 18.0f) * 0.5f;

        const float delayMs = std::clamp(delayMsRef.load(std::memory_order_relaxed), 20.0f, 1200.0f);
        const float fb      = std::clamp(feedbackRef.load(std::memory_order_relaxed), 0.0f, 0.95f);
        const bool  pp      = pingPongRef.load(std::memory_order_relaxed);
        const float level   = 0.35f + 0.65f * smoothedLevel;

        constexpr float windowMs = 2400.0f;

        const float dryH = maxHalfH * level;
        g.setColour(juce::Colour(0xffe2e8f0).withAlpha(0.8f));
        g.fillRoundedRectangle(x0 - 2.0f, yMid - dryH, 4.0f, dryH * 2.0f, 2.0f);

        float amp = std::max(0.15f, fb) * level;
        for (int tap = 1; tap <= 16; ++tap) {
            const float tMs = delayMs * static_cast<float>(tap);
            if (tMs > windowMs || amp < 0.03f)
                break;

            const float tx = x0 + (tMs / windowMs) * w;
            const float barH = maxHalfH * amp;

            g.setColour(accentColour.withAlpha(std::clamp(amp + 0.2f, 0.15f, 1.0f)));
            if (pp) {
                if (tap % 2 == 1)
                    g.fillRoundedRectangle(tx - 2.0f, yMid - barH, 4.0f, barH, 2.0f);
                else
                    g.fillRoundedRectangle(tx - 2.0f, yMid, 4.0f, barH, 2.0f);
            } else {
                g.fillRoundedRectangle(tx - 2.0f, yMid - barH, 4.0f, barH * 2.0f, 2.0f);
            }
            amp *= fb;
        }
    }

private:
    void timerCallback() override {
        float peak = 0.0f;
        float val = 0.0f;
        while (audioSource.pop(val))
            peak = std::max(peak, val);

        smoothedLevel = std::max(peak, smoothedLevel * 0.86f);
        repaint();
    }

    VisualizerFIFO& audioSource;
    std::atomic<float>& delayMsRef;
    std::atomic<float>& feedbackRef;
    std::atomic<bool>& pingPongRef;
    juce::Colour accentColour;
    float smoothedLevel = 0.0f;
};

// Real-time Gain Reduction & Dynamics Envelope Scope (Phase 2 Dynamics Suite)
class DynamicsScopeVisualizer : public juce::Component, private juce::Timer {
public:
    DynamicsScopeVisualizer(VisualizerFIFO& envFifo,
                            VisualizerFIFO& gainDeltaDbFifo,
                            juce::Colour accent,
                            bool bipolarDeltaMode = false)
        : envSource(envFifo),
          deltaSource(gainDeltaDbFifo),
          accentColour(accent),
          bipolar(bipolarDeltaMode)
    {
        envHistory.fill(0.0f);
        deltaHistory.fill(0.0f);
        startTimerHz(45);
    }

    ~DynamicsScopeVisualizer() override { stopTimer(); }

    void paint(juce::Graphics& g) override {
        const auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(juce::Colour(0xff0f1116));
        g.fillRoundedRectangle(bounds, 8.0f);

        const float x0 = bounds.getX() + 8.0f;
        const float w  = bounds.getWidth() - 16.0f;
        const float topY = bounds.getY() + 8.0f;
        const float botY = bounds.getBottom() - 8.0f;
        const float h = botY - topY;
        const float zeroY = bipolar ? (topY + h * 0.5f) : (topY + 4.0f);

        // Subtle horizontal dB grid lines
        g.setColour(juce::Colour(0xff1e232d));
        if (bipolar) {
            g.drawHorizontalLine(static_cast<int>(zeroY), x0, x0 + w);
            g.drawHorizontalLine(static_cast<int>(topY + h * 0.25f), x0, x0 + w);
            g.drawHorizontalLine(static_cast<int>(topY + h * 0.75f), x0, x0 + w);
        } else {
            g.drawHorizontalLine(static_cast<int>(zeroY), x0, x0 + w);
            g.drawHorizontalLine(static_cast<int>(zeroY + (botY - zeroY) * 0.33f), x0, x0 + w);
            g.drawHorizontalLine(static_cast<int>(zeroY + (botY - zeroY) * 0.66f), x0, x0 + w);
        }

        // Output envelope silhouette at bottom
        juce::Path envPath;
        envPath.startNewSubPath(x0, botY);
        for (int i = 0; i < kHistorySize; ++i) {
            const int idx = (head + i) % kHistorySize;
            const float x = x0 + (static_cast<float>(i) / static_cast<float>(kHistorySize - 1)) * w;
            const float amp = std::clamp(envHistory[static_cast<size_t>(idx)], 0.0f, 1.0f) * (h * 0.72f);
            envPath.lineTo(x, botY - amp);
        }
        envPath.lineTo(x0 + w, botY);
        envPath.closeSubPath();
        g.setColour(juce::Colour(0xff94a3b8).withAlpha(0.14f));
        g.fillPath(envPath);

        // Gain reduction / transient delta curve
        auto mapDbToY = [&](float db) noexcept {
            if (bipolar) {
                const float norm = std::clamp(db / 12.0f, -1.0f, 1.0f);
                return zeroY - norm * (h * 0.46f);
            }
            const float norm = std::clamp(-db / 24.0f, 0.0f, 1.0f);
            return zeroY + norm * (botY - zeroY);
        };

        juce::Path grFill;
        juce::Path grStroke;
        grFill.startNewSubPath(x0, zeroY);

        for (int i = 0; i < kHistorySize; ++i) {
            const int idx = (head + i) % kHistorySize;
            const float x = x0 + (static_cast<float>(i) / static_cast<float>(kHistorySize - 1)) * w;
            const float y = mapDbToY(deltaHistory[static_cast<size_t>(idx)]);
            grFill.lineTo(x, y);
            if (i == 0) grStroke.startNewSubPath(x, y);
            else        grStroke.lineTo(x, y);
        }
        grFill.lineTo(x0 + w, zeroY);
        grFill.closeSubPath();

        g.setColour(accentColour.withAlpha(0.24f));
        g.fillPath(grFill);

        g.setColour(accentColour.brighter(0.25f));
        g.strokePath(grStroke, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Frame border
        g.setColour(juce::Colour(0xff262b36));
        g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

        // Live dB readout badge in top-right corner
        juce::String readout;
        if (bipolar) {
            const float v = displayDb;
            readout = (v >= 0.05f ? "+" : "") + juce::String(v, 1) + " dB";
        } else {
            readout = juce::String(std::min(0.0f, displayDb), 1) + " dB GR";
        }
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.setColour(accentColour.brighter(0.3f));
        g.drawText(readout, bounds.reduced(10.0f, 5.0f), juce::Justification::topRight);
    }

private:
    static constexpr int kHistorySize = 128;

    void timerCallback() override {
        float eVal = 0.0f;
        bool updated = false;
        while (envSource.pop(eVal)) {
            envHistory[static_cast<size_t>(head)] = eVal;
            updated = true;
        }

        float dVal = 0.0f;
        float extremeDelta = 0.0f;
        bool hasDelta = false;
        while (deltaSource.pop(dVal)) {
            deltaHistory[static_cast<size_t>(head)] = dVal;
            if (!hasDelta || std::abs(dVal) > std::abs(extremeDelta))
                extremeDelta = dVal;
            hasDelta = true;
            updated = true;
        }

        if (hasDelta) {
            if (std::abs(extremeDelta) >= std::abs(displayDb))
                displayDb = extremeDelta;
            else
                displayDb *= 0.85f;
        } else {
            displayDb *= 0.90f;
        }

        if (updated) {
            head = (head + 1) % kHistorySize;
            repaint();
        }
    }

    VisualizerFIFO& envSource;
    VisualizerFIFO& deltaSource;
    juce::Colour accentColour;
    bool bipolar = false;
    std::array<float, kHistorySize> envHistory{};
    std::array<float, kHistorySize> deltaHistory{};
    int head = 0;
    float displayDb = 0.0f;
};

} // namespace SingleSuite
