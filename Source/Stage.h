#pragma once
#include "LightShared.h"
#include "Look.h"

// 3D-Buehne: zeigt genau die ausgegebenen DMX-Werte. Lampen ziehen = verschieben, Mausrad = Hoehe.
class Stage : public juce::Component
{
public:
    explicit Stage(LightRunner& r) : runner(r) {}

    void mouseDown(const juce::MouseEvent& e) override { dragStart = yaw; grabbed = fixtureAt(e.position); }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        auto& fixtures = runner.engine.fixtures;
        if (grabbed >= 0 && grabbed < (int) fixtures.size())
        {
            auto& f = fixtures[(size_t) grabbed];
            place(grabbed);
            const float k = scaleFactor(), D = (getHeight() * 0.56f - e.position.y) / k;
            if (std::abs(0.22f - D) > 0.02f)
            {
                const float z2 = juce::jlimit(-8.0f, 8.0f, (f.y - 1.8f - 13.0f * D) / (0.22f - D));
                const float x2 = (e.position.x - getWidth() * 0.5f) * std::max(3.0f, 13.0f - z2) / k;
                f.x = juce::jlimit(-6.0f, 6.0f, x2 * std::cos(yaw) + z2 * std::sin(yaw));
                f.z = juce::jlimit(-4.0f, 4.0f, -x2 * std::sin(yaw) + z2 * std::cos(yaw));
                f.placed = true;
            }
        }
        else yaw = juce::jlimit(-1.1f, 1.1f, dragStart + e.getDistanceFromDragStartX() * 0.006f);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { if (grabbed >= 0) { runner.save(); if (onMoved) onMoved(); } grabbed = -1; }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& d) override
    {
        const int i = fixtureAt(e.position);
        if (i < 0) return;
        place(i);
        auto& f = runner.engine.fixtures[(size_t) i];
        f.y = juce::jlimit(0.1f, 5.0f, f.y + d.deltaY * 1.5f);
        f.placed = true;
        repaint();
        if (onMoved) onMoved();
    }
    std::function<void()> onMoved;

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff050506));
        g.reduceClipRegion(getLocalBounds());
        g.setColour(juce::Colour(0xff1e1e22));
        for (int i = -6; i <= 6; ++i) line(g, { (float) i, 0, -4 }, { (float) i, 0, 4 });
        for (int i = -4; i <= 4; ++i) line(g, { -6, 0, (float) i }, { 6, 0, (float) i });
        g.setColour(juce::Colour(0xff55555c));
        line(g, { -5, 4, -1.5f }, { 5, 4, -1.5f }); line(g, { -5, 0, -1.5f }, { -5, 4, -1.5f }); line(g, { 5, 0, -1.5f }, { 5, 4, -1.5f });

        const auto& fixtures = runner.engine.fixtures;
        for (int i = 0; i < (int) fixtures.size(); ++i)
        {
            const auto pose = runner.engine.decode(fixtures[(size_t) i]);
            const V3 from = position(i);
            const float alpha = pose.strobe && (juce::Time::getMillisecondCounter() / 60) % 2 == 0 ? 0.0f : pose.dimmer;
            if (fixtures[(size_t) i].moving())
            {
                // am Boden strahlt der Kopf nach oben, haengend nach unten. Feld links/rechts = Strahl links/rechts
                const float a = (pose.pan - 0.5f) * 2.4f, b = (pose.tilt - 0.5f) * 2.0f, up = from.y > 1.8f ? -1.0f : 1.0f;
                const V3 dir { std::sin(a) * std::cos(b), up * std::cos(a) * std::cos(b), std::sin(b) };
                const float len = up > 0 ? 4.2f : from.y / std::max(0.25f, -dir.y);
                const V3 to { from.x + dir.x * len, std::max(0.0f, from.y + dir.y * len), from.z + dir.z * len };
                juce::Path cone;
                cone.startNewSubPath(project(from));
                cone.lineTo(project({ to.x - 0.55f, to.y, to.z }));
                cone.lineTo(project({ to.x + 0.55f, to.y, to.z }));
                cone.closeSubPath();
                g.setGradientFill({ pose.colour.withAlpha(alpha * 0.65f), project(from), pose.colour.withAlpha(alpha * 0.12f), project(to), false });
                g.fillPath(cone);
                spot(g, to, pose.colour.withAlpha(alpha * 0.45f), 0.55f);
            }
            else
            {
                const V3 top { from.x, from.y > 1.8f ? 0.0f : from.y + 2.5f, from.z + (from.y > 1.8f ? 1.0f : -0.3f) };
                juce::Path wash;
                wash.startNewSubPath(project(from));
                wash.lineTo(project({ top.x - 0.9f, top.y, top.z }));
                wash.lineTo(project({ top.x + 0.9f, top.y, top.z }));
                wash.closeSubPath();
                g.setGradientFill({ pose.colour.withAlpha(alpha * 0.6f), project(from), pose.colour.withAlpha(0.0f), project(top), false });
                g.fillPath(wash);
            }
            const auto at = project(from);
            g.setColour(juce::Colour(0xff2a2a2e)); g.fillEllipse(at.x - 8, at.y - 8, 16, 16);
            g.setColour(pose.colour.withAlpha(alpha)); g.fillEllipse(at.x - 5, at.y - 5, 10, 10);
        }
        g.setColour(theme::dim);
        g.setFont(juce::FontOptions(12.0f));
        g.drawText("3D-BUEHNE   leere Flaeche ziehen: drehen  |  Lampe ziehen: verschieben  |  Mausrad: Hoehe", getLocalBounds().reduced(8), juce::Justification::topLeft);
    }

private:
    struct V3 { float x, y, z; };
    V3 position(int index) const
    {
        const auto& fixtures = runner.engine.fixtures;
        const auto& f = fixtures[(size_t) index];
        if (f.placed) return { f.x, f.y, f.z };
        int same = 0, before = 0;
        for (int i = 0; i < (int) fixtures.size(); ++i)
            if (fixtures[(size_t) i].moving() == f.moving()) { ++same; if (i < index) ++before; }
        const float x = same > 1 ? -4.2f + 8.4f * before / (same - 1) : 0.0f;
        return f.moving() ? V3 { x, 0.15f, -1.0f } : V3 { x, 0.15f, -2.6f };
    }
    void place(int i)
    {
        auto& f = runner.engine.fixtures[(size_t) i];
        if (! f.placed) { const auto p = position(i); f.x = p.x; f.y = p.y; f.z = p.z; f.placed = true; }
    }
    int fixtureAt(juce::Point<float> p) const
    {
        for (int i = 0; i < (int) runner.engine.fixtures.size(); ++i)
            if (project(position(i)).getDistanceFrom(p) < 14.0f) return i;
        return -1;
    }
    float scaleFactor() const { return std::min(getWidth() * 1.05f, getHeight() * 1.9f); }
    juce::Point<float> project(V3 v) const
    {
        const float cs = std::cos(yaw), sn = std::sin(yaw);
        const float x = v.x * cs - v.z * sn, z = v.x * sn + v.z * cs;
        const float scale = scaleFactor() / std::max(3.0f, 13.0f - z);
        return { getWidth() * 0.5f + x * scale, getHeight() * 0.56f - (v.y - 1.8f - z * 0.22f) * scale };
    }
    void line(juce::Graphics& g, V3 a, V3 b) const { g.drawLine({ project(a), project(b) }, 1.0f); }
    void spot(juce::Graphics& g, V3 c, juce::Colour colour, float radius) const
    {
        const auto a = project(c), r = project({ c.x + radius, c.y, c.z });
        const float w = std::abs(r.x - a.x) + 4;
        g.setColour(colour);
        g.fillEllipse(a.x - w, a.y - w * 0.3f, w * 2, w * 0.6f);
    }
    LightRunner& runner;
    float yaw = 0.25f, dragStart = 0;
    int grabbed = -1;
};
