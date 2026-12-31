#pragma once
#include "Look.h"

// Animation, wenn ein DMX-Interface angesteckt wird
class DmxAnimation : public juce::Component, private juce::Timer
{
public:
    DmxAnimation() { setVisible(false); }
    void show(const juce::String& newTitle, const juce::String& newDetail)
    {
        title = newTitle; detail = newDetail;
        start = juce::Time::getMillisecondCounter();
        setVisible(true); toFront(false); setAlpha(1.0f);
        startTimerHz(60);
    }
    void mouseDown(const juce::MouseEvent&) override { finish(); }
    void paint(juce::Graphics& g) override
    {
        const float t = (juce::Time::getMillisecondCounter() - start) / 1000.0f;
        auto ease = [](float x) { x = juce::jlimit(0.0f, 1.0f, x); return 1.0f - std::pow(1.0f - x, 3.0f); };
        g.fillAll(juce::Colour(0xf0101011));
        const float cx = getWidth() * 0.5f, cy = getHeight() * 0.42f;
        const auto green = juce::Colour(0xff22c070);
        const float in = ease((t - 0.2f) / 0.6f); // Stecker faehrt ein
        const bool connected = in > 0.98f;

        if (connected)
            for (int i = 0; i < 3; ++i)
            {
                const float p = std::fmod((t - 0.8f) * 0.8f + i / 3.0f, 1.0f);
                if (p < 0) continue;
                g.setColour(green.withAlpha((1.0f - p) * 0.55f));
                const float r = 60 + p * 190;
                g.drawEllipse(cx - r, cy - r, r * 2, r * 2, 3.0f);
            }
        // Kasten
        const juce::Rectangle<float> box(cx - 70, cy - 45, 190, 90);
        g.setColour(juce::Colour(0xff2a2a2e)); g.fillRoundedRectangle(box, 10);
        g.setColour(connected ? green : theme::outline); g.drawRoundedRectangle(box, 10, 2);
        g.setColour(theme::text); g.setFont(juce::FontOptions(26.0f, juce::Font::bold)); g.drawText("DMX", box.withTrimmedBottom(18), juce::Justification::centred);
        g.setColour(connected ? green : juce::Colour(0xff55555c)); g.fillEllipse(cx + 19, cy + 18, 12, 12);
        // USB-Stecker von links
        const float px = cx - 70 - 46 - (1.0f - in) * 220;
        g.setColour(juce::Colour(0xff55555c)); g.fillRect(px - 220, cy - 4, 200.0f, 8.0f);
        g.fillRoundedRectangle(px - 30, cy - 17, 48, 34, 5);
        g.setColour(juce::Colour(0xffb8b8bd)); g.fillRect(px + 18, cy - 11, 28.0f, 22.0f);
        // XLR-Ausgang mit 3 Polen
        g.setColour(juce::Colour(0xff55555c)); g.fillEllipse(box.getRight() - 4, cy - 24, 48, 48);
        g.setColour(juce::Colour(0xff101011));
        for (auto p : { juce::Point<float>(-9, -6), juce::Point<float>(9, -6), juce::Point<float>(0, 10) })
            g.fillEllipse(box.getRight() + 20 + p.x - 4, cy + p.y - 4, 8, 8);
        // Lichtkegel, wenn verbunden
        if (connected)
            for (int i = 0; i < 3; ++i)
            {
                const float a = std::sin(t * 2.2f + i * 2.1f) * 0.45f + (i - 1) * 0.35f;
                const juce::Point<float> from(cx + 25, cy - 45);
                juce::Path beam;
                beam.addTriangle(from.x, from.y, from.x + std::sin(a - 0.08f) * 230, from.y - std::cos(a - 0.08f) * 230,
                                 from.x + std::sin(a + 0.08f) * 230, from.y - std::cos(a + 0.08f) * 230);
                g.setColour((i == 0 ? theme::cyan : i == 1 ? theme::pink : green).withAlpha(0.28f * ease((t - 0.9f) / 0.5f)));
                g.fillPath(beam);
            }
        const float a = ease((t - 0.8f) / 0.4f);
        g.setColour(juce::Colours::white.withAlpha(a));
        g.setFont(juce::FontOptions(34.0f, juce::Font::bold));
        g.drawText(title, 0, (int) cy + 90, getWidth(), 44, juce::Justification::centred);
        g.setColour(theme::text.withAlpha(a * 0.8f));
        g.setFont(juce::FontOptions(17.0f));
        g.drawFittedText(detail, getWidth() / 2 - 420, (int) cy + 138, 840, 60, juce::Justification::centredTop, 3);
    }

private:
    void timerCallback() override
    {
        const float t = (juce::Time::getMillisecondCounter() - start) / 1000.0f;
        if (t > 4.2f) setAlpha(juce::jlimit(0.0f, 1.0f, (4.8f - t) / 0.6f));
        if (t > 4.8f) finish();
        repaint();
    }
    void finish() { stopTimer(); setVisible(false); }
    juce::String title, detail;
    juce::uint32 start = 0;
};
