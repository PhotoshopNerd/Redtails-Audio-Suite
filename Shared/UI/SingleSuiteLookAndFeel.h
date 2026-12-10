#pragma once
#include <JuceHeader.h>
#include "SingleSuiteTheme.h"
#include <cmath>

namespace SingleSuite {

class SingleSuiteLookAndFeel : public juce::LookAndFeel_V4 {
public:
    explicit SingleSuiteLookAndFeel(PluginTheme t) : theme(std::move(t)) {
        setColour(juce::Slider::thumbColourId, theme.accentColor);
        setColour(juce::Slider::rotarySliderFillColourId, theme.accentColor);
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff2a2d34));
        setColour(juce::Label::textColourId, juce::Colour(0xffe6e9ef));
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1b1e24));
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff343944));
        setColour(juce::ComboBox::textColourId, juce::Colour(0xffe6e9ef));
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff1b1e24));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, theme.accentColor.withAlpha(0.35f));
    }

    const PluginTheme& getTheme() const noexcept { return theme; }

    // Procedural textured endcheek renderer (zero image assets required)
    void drawEndcheek(juce::Graphics& g, juce::Rectangle<float> area, bool isLeft) const {
        g.saveState();
        g.reduceClipRegion(area.toNearestInt());

        const auto base = theme.endcheekBase;
        // Base bevel gradient
        juce::ColourGradient grad(
            base.brighter(0.18f), isLeft ? area.getX() : area.getRight(), area.getY(),
            base.darker(0.35f),   isLeft ? area.getRight() : area.getX(), area.getBottom(),
            false);
        g.setGradientFill(grad);
        g.fillRect(area);

        switch (theme.endcheekStyle) {
            case EndcheekStyle::WalnutWood: {
                // Organic vertical woodgrain fibers
                for (int i = 0; i < 24; ++i) {
                    const float x = area.getX() + (area.getWidth() * static_cast<float>(i) / 24.0f);
                    juce::Path grain;
                    grain.startNewSubPath(x, area.getY());
                    for (float y = area.getY(); y <= area.getBottom(); y += 14.0f) {
                        const float wobble = std::sin(y * 0.025f + static_cast<float>(i) * 0.9f) * 2.2f;
                        grain.lineTo(x + wobble, y);
                    }
                    g.setColour((i % 3 == 0 ? base.darker(0.45f) : base.brighter(0.12f)).withAlpha(0.28f));
                    g.strokePath(grain, juce::PathStrokeType(1.1f));
                }
                break;
            }
            case EndcheekStyle::BrushedAluminum: {
                // Fine horizontal brushed metal striations
                for (float y = area.getY(); y < area.getBottom(); y += 2.0f) {
                    const float alpha = 0.04f + 0.06f * std::abs(std::sin(y * 0.37f));
                    g.setColour(juce::Colours::white.withAlpha(alpha));
                    g.drawHorizontalLine(static_cast<int>(y), area.getX(), area.getRight());
                }
                break;
            }
            case EndcheekStyle::CarbonWeave: {
                // Diagonal twill weave pattern
                g.setColour(juce::Colours::white.withAlpha(0.06f));
                for (float y = area.getY(); y < area.getBottom(); y += 6.0f) {
                    for (float x = area.getX(); x < area.getRight(); x += 6.0f) {
                        const bool alt = (static_cast<int>(x / 6.0f) + static_cast<int>(y / 6.0f)) % 2 == 0;
                        g.fillRect(x, y, alt ? 4.0f : 2.0f, alt ? 2.0f : 4.0f);
                    }
                }
                break;
            }
            case EndcheekStyle::TolexLeather: {
                // Pebbled amp-cabinet texture
                juce::Random rng(isLeft ? 104729 : 1299709);
                for (int i = 0; i < 160; ++i) {
                    const float px = area.getX() + rng.nextFloat() * area.getWidth();
                    const float py = area.getY() + rng.nextFloat() * area.getHeight();
                    const float r  = 1.2f + rng.nextFloat() * 1.8f;
                    g.setColour((i % 2 == 0 ? juce::Colours::black : juce::Colours::white).withAlpha(0.08f));
                    g.fillEllipse(px, py, r, r);
                }
                break;
            }
            case EndcheekStyle::HammeredBrass: {
                // Subtle hammered dimples
                juce::Random rng(isLeft ? 4242 : 8484);
                for (int i = 0; i < 45; ++i) {
                    const float px = area.getX() + rng.nextFloat() * area.getWidth();
                    const float py = area.getY() + rng.nextFloat() * area.getHeight();
                    const float r  = 4.0f + rng.nextFloat() * 5.0f;
                    g.setColour(juce::Colours::white.withAlpha(0.05f));
                    g.fillEllipse(px - r * 0.5f, py - r * 0.5f, r, r);
                    g.setColour(juce::Colours::black.withAlpha(0.10f));
                    g.drawEllipse(px - r * 0.5f, py - r * 0.5f, r, r, 0.8f);
                }
                break;
            }
            case EndcheekStyle::AnodizedSlate: {
                // Matte micro-grain with accent pinstripe
                g.setColour(theme.accentColor.withAlpha(0.35f));
                const float stripeX = isLeft ? area.getRight() - 3.0f : area.getX() + 2.0f;
                g.fillRect(stripeX, area.getY() + 12.0f, 1.5f, area.getHeight() - 24.0f);
                break;
            }
        }

        // Inner shadow & rack screw accents
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        const float edgeX = isLeft ? area.getRight() - 1.5f : area.getX();
        g.fillRect(edgeX, area.getY(), 1.5f, area.getHeight());

        auto drawScrew = [&](float cx, float cy) {
            g.setColour(juce::Colour(0xff181a1f));
            g.fillEllipse(cx - 4.0f, cy - 4.0f, 8.0f, 8.0f);
            g.setColour(juce::Colour(0xff5a606d));
            g.drawEllipse(cx - 3.5f, cy - 3.5f, 7.0f, 7.0f, 1.0f);
            g.drawLine(cx - 2.2f, cy - 1.5f, cx + 2.2f, cy + 1.5f, 1.0f);
        };
        drawScrew(area.getCentreX(), area.getY() + 16.0f);
        drawScrew(area.getCentreX(), area.getBottom() - 16.0f);

        g.restoreState();
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, const float rotaryStartAngle,
                          const float rotaryEndAngle, juce::Slider& slider) override {
        const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                   static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // Background track arc
        const float arcRadius = radius - 3.0f;
        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colour(0xff252932));
        g.strokePath(bgArc, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active value arc
        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(slider.isEnabled() ? theme.accentColor : theme.accentColor.withAlpha(0.35f));
        g.strokePath(valArc, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Knob cap with subtle metallic gradient
        const float capR = radius * 0.72f;
        juce::ColourGradient capGrad(juce::Colour(0xff343944), centre.x, centre.y - capR,
                                     juce::Colour(0xff191c22), centre.x, centre.y + capR, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

        g.setColour(juce::Colour(0xff4a5160).withAlpha(0.55f));
        g.drawEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

        // Indicator pointer
        juce::Path pointer;
        const float pLen = capR * 0.62f;
        pointer.addRoundedRectangle(-1.5f, -capR + 3.0f, 3.0f, pLen, 1.5f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
        g.setColour(theme.accentColor.brighter(0.25f));
        g.fillPath(pointer);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour&, bool isHighlighted, bool isDown) override {
        const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        auto bg = button.getToggleState() ? theme.accentColor.withAlpha(0.25f) : juce::Colour(0xff1e222a);
        if (isDown) bg = bg.brighter(0.15f);
        else if (isHighlighted) bg = bg.brighter(0.08f);

        g.setColour(bg);
        g.fillRoundedRectangle(bounds, 5.0f);
        g.setColour(button.getToggleState() ? theme.accentColor : juce::Colour(0xff3a404d));
        g.drawRoundedRectangle(bounds, 5.0f, 1.0f);
    }

private:
    PluginTheme theme;
};

} // namespace SingleSuite
