#pragma once
#include "LightShared.h"
#include "Look.h"

// Grosser animierter Knopf oben: LIGHT MODE (schwenkende Strahler) und AUTO LIGHT (Lichtring im Takt)
class ModeButton : public juce::Button
{
public:
    explicit ModeButton(bool isAuto) : juce::Button({}), autoLight(isAuto) { setWantsKeyboardFocus(false); }
    bool active = false, inLight = false;
    float glow = 0, spin = 0, level = 0;
    juce::Colour beamA { theme::cyan }, beamB { theme::pink };

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        const auto accent = autoLight ? juce::Colour(0xff22c070) : (inLight ? theme::cyan : juce::Colour(0xfff0a020));
        auto r = getLocalBounds().toFloat().reduced(2.0f + (down ? 1.5f : 0.0f));
        g.setGradientFill({ theme::panel.interpolatedWith(accent.darker(0.45f), glow * 0.75f).brighter(over ? 0.12f : 0.0f), r.getTopLeft(),
                            theme::panel.interpolatedWith(accent.darker(0.85f), glow * 0.75f), r.getBottomRight(), false });
        g.fillRoundedRectangle(r, 8);
        g.setColour(theme::outline.interpolatedWith(accent, std::max(glow, over ? 0.6f : 0.0f)));
        g.drawRoundedRectangle(r, 8, 1.0f + glow * 1.5f);
        g.setColour(accent.withAlpha(glow));
        g.fillRoundedRectangle(r.getCentreX() - r.getWidth() * 0.4f * glow, r.getBottom() - 6, r.getWidth() * 0.8f * glow, 3, 1.5f);

        auto icon = r.removeFromLeft(70).reduced(10);
        const float cx = icon.getCentreX(), cy = icon.getCentreY();
        if (autoLight)
        {
            for (int i = 0; i < 12; ++i)
            {
                const float a = i * 0.5236f, lit = active ? 0.3f + 0.7f * (float) std::pow(0.5 + 0.5 * std::sin(a - spin * 2), 3.0) : 0.2f;
                g.setColour((i % 2 == 0 ? beamA : beamB).withAlpha(lit));
                g.fillEllipse(cx + std::cos(a) * 19 - 3, cy + std::sin(a) * 19 - 3, 6, 6);
            }
            g.setColour(active ? accent : theme::dim);
            const float size = 7 + (active ? level * 5 : 0.0f);
            g.fillEllipse(cx - size, cy - size, size * 2, size * 2);
        }
        else if (! inLight)
            for (int i = 0; i < 2; ++i)
            {
                const float x = cx + (i == 0 ? -13.0f : 13.0f), swing = std::sin(spin + i * 2.4f) * 0.55f;
                juce::Path beam;
                beam.addTriangle(x, icon.getY(), x + std::sin(swing - 0.25f) * 40, icon.getBottom(), x + std::sin(swing + 0.25f) * 40, icon.getBottom());
                g.setColour((i == 0 ? beamA : beamB).withAlpha(0.65f));
                g.fillPath(beam);
                g.setColour(theme::text); g.fillEllipse(x - 4, icon.getY() - 3, 8, 8);
            }
        else
        {
            g.setColour(juce::Colour(0xff050506)); g.fillEllipse(cx - 20, cy - 20, 40, 40);
            g.setColour(theme::outline.brighter(0.4f)); g.drawEllipse(cx - 20, cy - 20, 40, 40, 1.5f);
            g.setColour(accent); g.fillEllipse(cx - 7 - level * 3, cy - 7 - level * 3, 14 + level * 6, 14 + level * 6);
            g.setColour(juce::Colours::white); g.drawLine(cx, cy, cx + std::sin(spin) * 19, cy - std::cos(spin) * 19, 2.0f);
        }
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(21.0f, juce::Font::bold));
        const auto title = autoLight ? (active ? "AUTO LIGHT: AN" : "AUTO LIGHT") : (inLight ? "DJ MODE" : "LIGHT MODE");
        g.drawText(title, r.removeFromTop(r.getHeight() * 0.62f).withTrimmedTop(6), juce::Justification::centredLeft);
        g.setFont(juce::FontOptions(11.5f));
        g.setColour(juce::Colours::white.withAlpha(0.65f));
        g.drawText(autoLight ? "Beat-synchrone KI-Lichtshow" : (inLight ? "Zurueck zu Decks und Mixer" : "Effekte - Bewegung - 3D - DMX"),
                   r.withTrimmedBottom(8), juce::Justification::centredLeft);
    }

private:
    const bool autoLight;
};
