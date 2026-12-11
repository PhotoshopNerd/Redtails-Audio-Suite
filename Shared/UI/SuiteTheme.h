#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace redtails::theme
{

enum class EndcheekMaterial
{
    CarbonWeave = 0,
    WalnutWood,
    HammeredBrass,
    AnodizedSlate
};

struct PluginTheme
{
    juce::String name;
    juce::Colour accent;
    juce::Colour accentDim;
    juce::Colour chassisBg;
    juce::Colour faceplateBg;
    juce::Colour drawerBg;
    juce::Colour controlTrack;
    juce::Colour textPrimary;
    juce::Colour textSecondary;
    EndcheekMaterial endcheek;
};

inline PluginTheme getFilterTheme()
{
    const auto accent = juce::Colour(0xff14b8a6); // Seafoam Teal
    return {
        "Redtails Filter",
        accent,
        accent.withAlpha(0.28f),
        juce::Colour(0xff0f1417),
        juce::Colour(0xff151c20),
        juce::Colour(0xff10161a),
        juce::Colour(0xff232e35),
        juce::Colour(0xfff1f5f9),
        juce::Colour(0xff94a3b8),
        EndcheekMaterial::CarbonWeave
    };
}

inline PluginTheme getRotaryTheme()
{
    const auto accent = juce::Colour(0xfff43f5e); // Crimson Rose
    return {
        "Redtails Rotary",
        accent,
        accent.withAlpha(0.28f),
        juce::Colour(0xff161113),
        juce::Colour(0xff1e1619),
        juce::Colour(0xff171113),
        juce::Colour(0xff332429),
        juce::Colour(0xfff8fafc),
        juce::Colour(0xffcbd5e1),
        EndcheekMaterial::WalnutWood
    };
}

inline PluginTheme getSaturatorTheme()
{
    const auto accent = juce::Colour(0xffd97706); // Molten Ochre
    return {
        "Redtails Saturator",
        accent,
        accent.withAlpha(0.28f),
        juce::Colour(0xff16130f),
        juce::Colour(0xff1f1a14),
        juce::Colour(0xff17130f),
        juce::Colour(0xff342b20),
        juce::Colour(0xfffafaf9),
        juce::Colour(0xffd6d3d1),
        EndcheekMaterial::HammeredBrass
    };
}

inline PluginTheme getDeEsserTheme()
{
    const auto accent = juce::Colour(0xff8b5cf6); // Electric Lavender
    return {
        "Redtails De-Esser",
        accent,
        accent.withAlpha(0.28f),
        juce::Colour(0xff121118),
        juce::Colour(0xff191722),
        juce::Colour(0xff13111a),
        juce::Colour(0xff2a2638),
        juce::Colour(0xfff8fafc),
        juce::Colour(0xffcbd5e1),
        EndcheekMaterial::AnodizedSlate
    };
}

/**
 * Procedural hardware endcheek painter for left/right rack cheeks.
 */
class EndcheekRenderer
{
public:
    static void drawEndcheek(juce::Graphics& g,
                             juce::Rectangle<float> bounds,
                             EndcheekMaterial material,
                             bool isLeftCheek)
    {
        if (bounds.isEmpty())
            return;

        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(bounds.toNearestInt());

        switch (material)
        {
            case EndcheekMaterial::CarbonWeave:   drawCarbonWeave(g, bounds);   break;
            case EndcheekMaterial::WalnutWood:    drawWalnutWood(g, bounds);    break;
            case EndcheekMaterial::HammeredBrass: drawHammeredBrass(g, bounds); break;
            case EndcheekMaterial::AnodizedSlate: drawAnodizedSlate(g, bounds); break;
        }

        // Inner seam shadow and subtle specular bevel
        const float innerX = isLeftCheek ? bounds.getRight() - 1.5f : bounds.getX();
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillRect(innerX, bounds.getY(), 1.5f, bounds.getHeight());

        g.setColour(juce::Colours::white.withAlpha(0.08f));
        g.drawRect(bounds, 1.0f);
    }

private:
    static void drawCarbonWeave(juce::Graphics& g, juce::Rectangle<float> b)
    {
        g.setColour(juce::Colour(0xff14171a));
        g.fillRect(b);

        constexpr float cell = 6.0f;
        for (float y = b.getY(); y < b.getBottom(); y += cell)
        {
            const int row = static_cast<int>((y - b.getY()) / cell);
            for (float x = b.getX(); x < b.getRight(); x += cell)
            {
                const int col = static_cast<int>((x - b.getX()) / cell);
                const bool alt = ((row + col) & 1) == 0;
                g.setColour(alt ? juce::Colour(0xff1e2328) : juce::Colour(0xff101316));
                g.fillRect(x, y, cell - 0.5f, cell - 0.5f);

                g.setColour(juce::Colours::white.withAlpha(alt ? 0.05f : 0.02f));
                g.drawLine(x, y + cell, x + cell, y, 0.8f);
            }
        }
    }

    static void drawWalnutWood(juce::Graphics& g, juce::Rectangle<float> b)
    {
        juce::ColourGradient baseGrad(juce::Colour(0xff4a2c18), b.getX(), b.getY(),
                                      juce::Colour(0xff2b170b), b.getRight(), b.getBottom(), false);
        g.setGradientFill(baseGrad);
        g.fillRect(b);

        // Organic vertical woodgrain streaks
        for (float x = b.getX() + 1.5f; x < b.getRight(); x += 2.5f)
        {
            const float phase = (x - b.getX()) * 0.37f;
            juce::Path grain;
            grain.startNewSubPath(x, b.getY());
            for (float y = b.getY(); y <= b.getBottom(); y += 12.0f)
            {
                const float wave = std::sin(y * 0.045f + phase) * 1.4f;
                grain.lineTo(x + wave, y);
            }
            const bool darkStreak = (static_cast<int>(x) % 5) == 0;
            g.setColour(darkStreak ? juce::Colour(0x38140904) : juce::Colour(0x227c4a27));
            g.strokePath(grain, juce::PathStrokeType(1.1f));
        }
    }

    static void drawHammeredBrass(juce::Graphics& g, juce::Rectangle<float> b)
    {
        juce::ColourGradient brassGrad(juce::Colour(0xff785522), b.getX(), b.getY(),
                                       juce::Colour(0xff422d10), b.getRight(), b.getBottom(), false);
        g.setGradientFill(brassGrad);
        g.fillRect(b);

        // Subtle hammered dimple reflections
        constexpr float step = 9.0f;
        int row = 0;
        for (float y = b.getY() + 3.0f; y < b.getBottom(); y += step, ++row)
        {
            const float offset = (row & 1) ? (step * 0.5f) : 0.0f;
            for (float x = b.getX() + 2.0f + offset; x < b.getRight(); x += step)
            {
                g.setColour(juce::Colour(0x1ffbbf24));
                g.fillEllipse(x - 3.0f, y - 3.0f, 6.0f, 6.0f);
                g.setColour(juce::Colour(0x281c1206));
                g.drawEllipse(x - 3.2f, y - 3.2f, 6.4f, 6.4f, 0.7f);
            }
        }
    }

    static void drawAnodizedSlate(juce::Graphics& g, juce::Rectangle<float> b)
    {
        juce::ColourGradient slateGrad(juce::Colour(0xff2c313d), b.getX(), b.getY(),
                                       juce::Colour(0xff1a1d26), b.getRight(), b.getBottom(), false);
        g.setGradientFill(slateGrad);
        g.fillRect(b);

        // Fine micro-brushed horizontal grain
        for (float y = b.getY(); y < b.getBottom(); y += 2.0f)
        {
            const bool highlight = (static_cast<int>(y) % 4) == 0;
            g.setColour(highlight ? juce::Colours::white.withAlpha(0.03f)
                                  : juce::Colours::black.withAlpha(0.12f));
            g.drawHorizontalLine(static_cast<int>(y), b.getX(), b.getRight());
        }
    }
};

} // namespace redtails::theme
