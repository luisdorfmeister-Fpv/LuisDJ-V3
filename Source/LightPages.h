#pragma once
#include "Stage.h"

namespace lightui
{
const juce::Colour sceneColours[] { juce::Colour(0xff3d6fa8), juce::Colour(0xff2e9e5b), juce::Colour(0xffc78a1e),
                                    juce::Colour(0xffd23c36), juce::Colour(0xff6a58a8), juce::Colour(0xff4a4a50) };
inline void mark(juce::Button& b, bool on, juce::Colour c) { b.setColour(juce::TextButton::buttonColourId, on ? c : theme::panelLight); }
inline void add(juce::Component& parent, juce::Component& c) { parent.addAndMakeVisible(c); c.setWantsKeyboardFocus(false); }
inline void grid(juce::Rectangle<int>& area, juce::OwnedArray<juce::TextButton>& buttons, int perRow, int height)
{
    for (int i = 0; i < buttons.size(); i += perRow)
    {
        auto row = area.removeFromTop(height);
        const int w = row.getWidth() / perRow;
        for (int k = i; k < std::min(buttons.size(), i + perRow); ++k) buttons[k]->setBounds(row.removeFromLeft(w).reduced(2));
    }
}
inline void slider(juce::Component& parent, juce::Slider& s, juce::Label& l, const juce::String& name, double lo, double hi, double step, double value)
{
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    s.setRange(lo, hi, step);
    s.setValue(value, juce::dontSendNotification);
    l.setText(name, juce::dontSendNotification);
    l.setFont(juce::FontOptions(11.5f));
    add(parent, s); parent.addAndMakeVisible(l);
}
inline void sliderRow(juce::Rectangle<int>& area, juce::Label& l, juce::Slider& s)
{
    l.setBounds(area.removeFromTop(16));
    s.setBounds(area.removeFromTop(24));
}

struct Page : juce::Component
{
    LightRunner& runner;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> headings;
    explicit Page(LightRunner& r) : runner(r) {}
    virtual void refresh() {}
    virtual void reload() {} // Daten wurden ausgetauscht (Rueckgaengig, Laden)
    void heading(juce::Rectangle<int>& a, const juce::String& text) { headings.push_back({ text, a.removeFromTop(20) }); a.removeFromTop(2); }
    void paint(juce::Graphics& g) override
    {
        g.setColour(theme::dim);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        for (auto& h : headings) g.drawText(h.first, h.second, juce::Justification::bottomLeft);
    }
    // Wer etwas von Hand aendert, uebernimmt von der KI den aktuellen Look
    void takeOver()
    {
        auto& e = runner.engine;
        if (e.aiOn) { e.manual = e.current; e.aiOn = false; }
        if (e.manual.level <= 0) { e.manual.level = 1; if (e.manual.size <= 0) e.manual.size = 0.5f; }
    }
};

// ---------------- LIVE: Szenen, Effekte, Farben, Bewegung, Presets ----------------
struct LivePage : Page
{
    juce::OwnedArray<juce::TextButton> scenes, patterns, modes, palettes, moves, gobos;
    juce::Slider master, size, speed;
    juce::Label masterLabel, sizeLabel, speedLabel;
    juce::ToggleButton strobe { "KI darf Strobe" };
    juce::ComboBox presets;
    juce::TextButton savePreset { "Preset speichern" }, deletePreset { "Preset loeschen" };

    explicit LivePage(LightRunner& r) : Page(r)
    {
        auto make = [this](juce::OwnedArray<juce::TextButton>& list, int n, const std::function<juce::String(int)>& name, const std::function<void(int)>& click)
        {
            for (int i = 0; i < n; ++i) { auto* b = list.add(new juce::TextButton(name(i))); add(*this, *b); b->onClick = [click, i] { click(i); }; }
        };
        make(scenes, light::numScenes, [](int i) { return light::sceneName(i); }, [this](int i) { takeOver(); runner.engine.manual = light::sceneLook(i); });
        make(patterns, light::numPatterns, [](int i) { return light::patternName(i); }, [this](int i) { takeOver(); runner.engine.manual.pattern = i; });
        make(modes, light::numColourModes, [](int i) { return light::colourModeName(i); }, [this](int i) { takeOver(); runner.engine.manual.colour = i; });
        make(palettes, light::numPalettes, [](int i) { return light::paletteName(i); }, [this](int i) { takeOver(); runner.engine.manual.palette = i; });
        make(moves, light::numMoves, [](int i) { return light::moveName(i); }, [this](int i) { takeOver(); runner.engine.manual.move = i; });
        make(gobos, 9, [](int i) { return i == 0 ? juce::String("AUTO") : i == 1 ? juce::String("OFFEN") : "Gobo " + juce::String(i - 1); },
             [this](int i) { runner.engine.gobo = i - 1; });
        slider(*this, master, masterLabel, "HELLIGKEIT (Master)", 0, 1, 0, runner.engine.master);
        slider(*this, size, sizeLabel, "BEWEGUNG GROESSE", 0, 1, 0, 0.5);
        slider(*this, speed, speedLabel, "BEATS PRO RUNDE", 1, 32, 1, 8);
        master.onValueChange = [this] { runner.engine.master = (float) master.getValue(); };
        size.onValueChange = [this] { takeOver(); runner.engine.manual.size = (float) size.getValue(); };
        speed.onValueChange = [this] { takeOver(); runner.engine.manual.speed = (float) speed.getValue(); };
        add(*this, strobe); add(*this, presets); add(*this, savePreset); add(*this, deletePreset);
        strobe.setToggleState(runner.engine.allowStrobe, juce::dontSendNotification);
        strobe.onClick = [this] { runner.engine.allowStrobe = strobe.getToggleState(); };
        presets.setTextWhenNothingSelected("Preset laden ...");
        presets.onChange = [this]
        {
            const int i = presets.getSelectedId() - 1;
            if (i >= 0 && i < (int) runner.engine.presets.size()) { takeOver(); runner.engine.manual = runner.engine.presets[(size_t) i].look; }
        };
        savePreset.onClick = [this]
        {
            auto& e = runner.engine;
            e.presets.push_back({ "Preset " + juce::String((int) e.presets.size() + 1) + " - " + light::patternName(e.current.pattern), e.current });
            fill(); runner.save();
        };
        deletePreset.onClick = [this]
        {
            const int i = presets.getSelectedId() - 1;
            if (i >= 0 && i < (int) runner.engine.presets.size()) { runner.engine.presets.erase(runner.engine.presets.begin() + i); fill(); runner.save(); }
        };
        fill();
    }
    void reload() override
    {
        fill();
        master.setValue(runner.engine.master, juce::dontSendNotification);
        strobe.setToggleState(runner.engine.allowStrobe, juce::dontSendNotification);
    }
    void fill()
    {
        presets.clear(juce::dontSendNotification);
        for (int i = 0; i < (int) runner.engine.presets.size(); ++i) presets.addItem(runner.engine.presets[(size_t) i].name, i + 1);
    }
    void resized() override
    {
        headings.clear();
        auto r = getLocalBounds().reduced(10, 4);
        auto right = r.removeFromRight(250);
        r.removeFromRight(12);
        heading(r, "SZENEN");            grid(r, scenes, 6, 34);
        heading(r, "EFFEKTE (Muster)");  grid(r, patterns, 9, 34);
        heading(r, "FARBMODUS  -  zusammen mit den Mustern 170 Varianten"); grid(r, modes, 10, 34);
        heading(r, "FARBEN");            grid(r, palettes, 8, 30);
        heading(r, "BEWEGUNG");          grid(r, moves, 11, 30);
        heading(r, "GOBO (Moving Head)");  grid(r, gobos, 9, 30);
        right.removeFromTop(6);
        sliderRow(right, masterLabel, master); sliderRow(right, sizeLabel, size); sliderRow(right, speedLabel, speed);
        strobe.setBounds(right.removeFromTop(30));
        right.removeFromTop(8);
        presets.setBounds(right.removeFromTop(30).reduced(2));
        savePreset.setBounds(right.removeFromTop(32).reduced(2));
        deletePreset.setBounds(right.removeFromTop(32).reduced(2));
    }
    void refresh() override
    {
        const auto& c = runner.engine.current;
        for (int i = 0; i < scenes.size(); ++i)   mark(*scenes[i], runner.engine.source == "KI" && runner.engine.ai.scene == i, sceneColours[i]);
        for (int i = 0; i < patterns.size(); ++i) mark(*patterns[i], c.pattern == i, theme::cyan);
        for (int i = 0; i < modes.size(); ++i)    mark(*modes[i], c.colour == i, theme::cyan);
        for (int i = 0; i < palettes.size(); ++i) mark(*palettes[i], c.palette == i, light::paletteColour(i, 0).darker(0.5f));
        for (int i = 0; i < moves.size(); ++i)    mark(*moves[i], c.move == i, theme::cyan);
        for (int i = 0; i < gobos.size(); ++i)    mark(*gobos[i], runner.engine.gobo == i - 1, theme::cyan);
    }
};

// ---------------- BEWEGUNG: eigene Formen mit der Maus zeichnen ----------------
struct DrawPad : juce::Component
{
    LightRunner& runner;
    std::vector<juce::Point<float>> points; // 0..1
    explicit DrawPad(LightRunner& r) : runner(r) {}
    juce::Point<float> norm(juce::Point<float> p) const { return { juce::jlimit(0.0f, 1.0f, p.x / getWidth()), juce::jlimit(0.0f, 1.0f, p.y / getHeight()) }; }
    juce::Point<float> screen(juce::Point<float> p) const { return { p.x * getWidth(), p.y * getHeight() }; }
    void mouseDown(const juce::MouseEvent& e) override { points = { norm(e.position) }; repaint(); }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        const auto p = norm(e.position);
        if (points.empty() || (points.back().getDistanceFrom(p) > 0.015f && points.size() < 900)) points.push_back(p);
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff050506));
        g.setColour(theme::outline);
        g.drawRect(getLocalBounds());
        g.drawHorizontalLine(getHeight() / 2, 0, (float) getWidth());
        g.drawVerticalLine(getWidth() / 2, 0, (float) getHeight());
        const auto& e = runner.engine;
        g.setColour(theme::dim);
        g.drawRect(juce::Rectangle<float>(screen({ e.panMin, e.tiltMin }), screen({ e.panMax, e.tiltMax })), 1.0f);
        g.setFont(juce::FontOptions(11.0f));
        g.drawText(points.empty() ? "Hier mit der Maus zeichnen" : "PAN ->   TILT v", getLocalBounds().reduced(6), juce::Justification::topLeft);
        if (points.size() > 1)
        {
            juce::Path path;
            path.startNewSubPath(screen(points.front()));
            for (auto& p : points) path.lineTo(screen(p));
            g.setColour(theme::cyan);
            g.strokePath(path, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved));
            g.setColour(juce::Colour(0xff3cc45a)); g.fillEllipse(juce::Rectangle<float>(10, 10).withCentre(screen(points.front())));
            g.setColour(theme::pink); g.fillEllipse(juce::Rectangle<float>(10, 10).withCentre(screen(points.back())));
        }
        // Live: wo stehen die Koepfe gerade?
        g.setColour(juce::Colours::white);
        for (auto& f : e.fixtures)
            if (f.moving()) { const auto p = e.decode(f); g.fillEllipse(juce::Rectangle<float>(7, 7).withCentre(screen({ p.pan, p.tilt }))); }
    }
};

struct MovePage : Page
{
    DrawPad pad;
    juce::ComboBox list;
    juce::TextEditor name;
    juce::TextButton save { "Speichern" }, copy { "Kopieren" }, flipX { "Spiegeln <->" }, flipY { "Spiegeln hoch/runter" }, turn { "Richtung der Form" },
                     combine { "Anhaengen (kombinieren)" }, use { "Auf Lampen anwenden" }, remove { "Loeschen" };
    juce::ToggleButton reverse { "Rueckwaerts laufen" }, mirror { "Rechte Seite spiegeln" };
    juce::Slider limits[4], size, speed;
    juce::Label limitLabels[4], sizeLabel, speedLabel;

    explicit MovePage(LightRunner& r) : Page(r), pad(r)
    {
        auto& e = runner.engine;
        add(*this, pad); add(*this, list); addAndMakeVisible(name);
        for (auto* b : { &save, &copy, &flipX, &flipY, &turn, &combine, &use, &remove }) add(*this, *b);
        add(*this, reverse); add(*this, mirror);
        name.setTextToShowWhenEmpty("Name der Bewegung", theme::dim);
        list.setTextWhenNothingSelected("Gespeicherte Bewegung laden ...");
        list.onChange = [this] { const int i = list.getSelectedId() - 1; auto& paths = runner.engine.paths;
            if (i >= 0 && i < (int) paths.size()) { pad.points = paths[(size_t) i].points; name.setText(paths[(size_t) i].name, false); pad.repaint(); } };
        save.onClick = [this] { store(false); };
        copy.onClick = [this] { store(true); };
        flipX.onClick = [this] { for (auto& p : pad.points) p.x = 1 - p.x; pad.repaint(); };
        flipY.onClick = [this] { for (auto& p : pad.points) p.y = 1 - p.y; pad.repaint(); };
        turn.onClick = [this] { std::reverse(pad.points.begin(), pad.points.end()); pad.repaint(); };
        combine.onClick = [this] { const int i = list.getSelectedId() - 1;
            if (i >= 0 && i < (int) runner.engine.paths.size() && pad.points.size() < 1500)
            { auto& more = runner.engine.paths[(size_t) i].points; pad.points.insert(pad.points.end(), more.begin(), more.end()); pad.repaint(); } };
        use.onClick = [this] { const int i = store(false); if (i >= 0) { takeOver(); runner.engine.manual.move = light::numMoves + i; } };
        remove.onClick = [this] { const int i = list.getSelectedId() - 1;
            if (i >= 0 && i < (int) runner.engine.paths.size()) { runner.engine.paths.erase(runner.engine.paths.begin() + i); pad.points.clear(); name.clear(); fill(); runner.save(); pad.repaint(); } };
        reverse.setToggleState(e.reverse, juce::dontSendNotification);
        mirror.setToggleState(e.mirror, juce::dontSendNotification);
        reverse.onClick = [this] { runner.engine.reverse = reverse.getToggleState(); };
        mirror.onClick = [this] { runner.engine.mirror = mirror.getToggleState(); };
        const char* names[] { "PAN Grenze links", "PAN Grenze rechts", "TILT Grenze oben", "TILT Grenze unten" };
        float* values[] { &e.panMin, &e.panMax, &e.tiltMin, &e.tiltMax };
        for (int i = 0; i < 4; ++i)
        {
            slider(*this, limits[i], limitLabels[i], names[i], 0, 1, 0, *values[i]);
            limits[i].onValueChange = [this, i, v = values[i]] { *v = (float) limits[i].getValue(); pad.repaint(); };
        }
        slider(*this, size, sizeLabel, "GROESSE", 0, 1, 0, 0.8);
        slider(*this, speed, speedLabel, "GESCHWINDIGKEIT (Beats pro Runde, BPM-synchron)", 1, 32, 1, 8);
        size.onValueChange = [this] { takeOver(); runner.engine.manual.size = (float) size.getValue(); };
        speed.onValueChange = [this] { takeOver(); runner.engine.manual.speed = (float) speed.getValue(); };
        fill();
    }
    int store(bool asCopy)
    {
        if (pad.points.size() < 2) return -1;
        auto& paths = runner.engine.paths;
        auto title = name.getText().trim();
        if (title.isEmpty()) title = "Form " + juce::String((int) paths.size() + 1);
        if (asCopy) title << " Kopie";
        int found = -1;
        for (int i = 0; i < (int) paths.size(); ++i) if (paths[(size_t) i].name == title) found = i;
        if (found < 0) { paths.push_back({ title, pad.points }); found = (int) paths.size() - 1; }
        else paths[(size_t) found].points = pad.points;
        name.setText(title, false);
        fill(); list.setSelectedId(found + 1, juce::dontSendNotification);
        runner.save();
        return found;
    }
    void fill()
    {
        list.clear(juce::dontSendNotification);
        for (int i = 0; i < (int) runner.engine.paths.size(); ++i) list.addItem(runner.engine.paths[(size_t) i].name, i + 1);
    }
    void resized() override
    {
        headings.clear();
        auto r = getLocalBounds().reduced(10, 4);
        auto left = r.removeFromLeft(std::min(r.getWidth() / 2, 560));
        heading(left, "ZEICHNEN: Gruen = Start, Rot = Ende, Weiss = Koepfe live");
        pad.setBounds(left);
        r.removeFromLeft(14);
        auto a = r.removeFromLeft(r.getWidth() / 2 - 8);
        r.removeFromLeft(16);
        heading(a, "EIGENE BEWEGUNGEN");
        list.setBounds(a.removeFromTop(30).reduced(2));
        name.setBounds(a.removeFromTop(30).reduced(2));
        for (auto* b : { &save, &copy, &flipX, &flipY, &turn, &combine, &use, &remove }) b->setBounds(a.removeFromTop(32).reduced(2));
        heading(r, "EINSTELLUNGEN");
        for (int i = 0; i < 4; ++i) sliderRow(r, limitLabels[i], limits[i]);
        sliderRow(r, sizeLabel, size); sliderRow(r, speedLabel, speed);
        reverse.setBounds(r.removeFromTop(28)); mirror.setBounds(r.removeFromTop(28));
    }
    void reload() override { fill(); pad.repaint(); }
    void refresh() override { pad.repaint(); }
};

// ---------------- ARRANGEMENT: Zeitleiste mit 4 Spuren ----------------
class Timeline : public juce::Component, public juce::DragAndDropTarget
{
public:
    explicit Timeline(LightRunner& r) : runner(r) {}
    int brushLane = light::SceneLane, brushValue = light::Drop;
    static constexpr float perBeat = 9.0f, header = 86.0f;
    juce::String track;
    double viewStart = -4;
    bool follow = true;

    void sync()
    {
        if (runner.input.playing && drag < 0)
        {
            if (runner.input.track != track) { track = runner.input.track; follow = true; }
            if (follow) viewStart = std::max(-4.0, std::floor(runner.input.beat / 16.0) * 16.0 - 8.0);
        }
    }
    juce::String valueName(int lane, int value) const
    {
        return lane == light::SceneLane ? light::sceneName(value) : lane == light::EffectLane ? light::patternName(value)
             : lane == light::ColourLane ? light::paletteName(value) : runner.engine.moveLabel(value);
    }
    static juce::Colour valueColour(int lane, int value)
    {
        return lane == light::SceneLane ? sceneColours[value] : lane == light::EffectLane ? juce::Colour(0xff2a6f9e)
             : lane == light::ColourLane ? light::paletteColour(value, 0).darker(0.45f) : juce::Colour(0xff46586a);
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(theme::panel);
        const float w = (float) getWidth(), h = (float) getHeight(), lane = laneHeight();
        g.setFont(juce::FontOptions(12.0f));
        for (int beat = (int) std::floor(viewStart / 4.0) * 4; xOf(beat) < w; beat += 4)
        {
            const float x = xOf(beat);
            if (x < header) continue;
            g.setColour(beat % 16 == 0 ? theme::outline.brighter(0.3f) : theme::outline);
            g.fillRect(x, 18.0f, 1.0f, h - 18);
            if (beat >= 0 && beat % 16 == 0) { g.setColour(theme::dim); g.drawText("Takt " + juce::String(beat / 4 + 1), (int) x + 3, 2, 80, 14, juce::Justification::left); }
        }
        if (track.isNotEmpty())
        {
            juce::Graphics::ScopedSaveState state(g);
            g.reduceClipRegion((int) header, 0, getWidth() - (int) header, getHeight());
            for (auto& b : runner.engine.arrangements[track])
            {
                juce::Rectangle<float> r(xOf(b.start), laneTop(b.lane), (float) b.length * perBeat, lane);
                g.setColour(valueColour(b.lane, b.value)); g.fillRoundedRectangle(r.reduced(1), 3);
                if (b.fade > 0) { g.setColour(juce::Colours::black.withAlpha(0.45f)); juce::Path p; p.addTriangle(r.getX(), r.getY(), r.getX() + b.fade * perBeat, r.getY(), r.getX(), r.getBottom()); g.fillPath(p); }
                g.setColour(juce::Colours::white.withAlpha(0.6f)); g.fillRect(r.getRight() - 6, r.getY() + 5, 2.0f, r.getHeight() - 10);
                g.setColour(juce::Colours::white); g.drawText(valueName(b.lane, b.value), r.withLeft(std::max(r.getX(), header)).reduced(8, 0), juce::Justification::centredLeft);
            }
            if (runner.input.playing && runner.input.track == track) { g.setColour(juce::Colours::white); g.fillRect(xOf(runner.input.beat), 0.0f, 2.0f, h); }
        }
        for (int l = 0; l < light::numLanes; ++l)
        {
            g.setColour(theme::panelLight); g.fillRect(0.0f, laneTop(l) + 1, header - 4, lane - 2);
            g.setColour(theme::text); g.drawText(light::laneName(l), 6, (int) laneTop(l), (int) header - 10, (int) lane, juce::Justification::centredLeft);
        }
        g.setColour(theme::dim);
        g.drawText(track.isEmpty() ? juce::String("Starte im DJ MODE einen Titel, dann kannst du seine Lichtshow bauen.") : track,
                   getLocalBounds().reduced(8, 3), juce::Justification::bottomRight);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        drag = -1;
        if (track.isEmpty() || e.position.x < header) return;
        auto& blocks = runner.engine.arrangements[track];
        const double beat = beatOf(e.position.x);
        const int lane = laneAt(e.position.y);
        for (int i = (int) blocks.size() - 1; i >= 0; --i)
            if (blocks[(size_t) i].lane == lane && beat >= blocks[(size_t) i].start && beat < blocks[(size_t) i].start + blocks[(size_t) i].length) { drag = i; break; }
        if (e.mods.isPopupMenu()) { if (drag >= 0) blocks.erase(blocks.begin() + drag); drag = -1; runner.save(); repaint(); return; }
        if (e.mods.isShiftDown() && drag >= 0) { auto& b = blocks[(size_t) drag]; b.fade = b.fade >= 8 ? 0 : b.fade + 4; drag = -1; runner.save(); repaint(); return; }
        if (drag < 0 && lane == brushLane) drag = create(beat, lane, brushValue);
        if (drag < 0) return;
        const auto& b = blocks[(size_t) drag];
        resizing = xOf(b.start + b.length) - e.position.x < 12;
        moveStart = ! resizing && e.position.x - xOf(b.start) < 10;
        grab = beat - b.start;
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (track.isEmpty() || drag < 0) return;
        auto& blocks = runner.engine.arrangements[track];
        if (drag >= (int) blocks.size()) return;
        auto& b = blocks[(size_t) drag];
        const double beat = beatOf(e.position.x);
        if (resizing) b.length = std::max(4.0, std::round((beat - b.start) / 4.0) * 4.0);
        else if (moveStart)
        {
            const double end = b.start + b.length;
            b.start = juce::jlimit(0.0, end - 4.0, std::round(beat / 4.0) * 4.0);
            b.length = end - b.start;
        }
        else b.start = std::max(0.0, std::round((beat - grab) / 4.0) * 4.0);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { if (drag >= 0) runner.save(); drag = -1; }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& d) override
    {
        follow = false;
        viewStart = std::max(-4.0, viewStart - (d.deltaY + d.deltaX) * 64.0);
        repaint();
    }
    bool isInterestedInDragSource(const SourceDetails& d) override { return track.isNotEmpty() && d.description.isInt(); }
    void itemDropped(const SourceDetails& d) override
    {
        const int code = (int) d.description; // Spur * 1000 + Wert
        create(beatOf((float) d.localPosition.x), code / 1000, code % 1000);
        runner.save(); repaint();
    }

private:
    int create(double beat, int lane, int value)
    {
        auto& blocks = runner.engine.arrangements[track];
        blocks.push_back({ std::max(0.0, std::floor(beat / 4.0) * 4.0), 16.0, lane, value, 0 });
        return (int) blocks.size() - 1;
    }
    float laneHeight() const { return (getHeight() - 38) / (float) light::numLanes; }
    float laneTop(int l) const { return 19.0f + l * laneHeight(); }
    int laneAt(float y) const { return juce::jlimit(0, light::numLanes - 1, (int) ((y - 19.0f) / laneHeight())); }
    float xOf(double beat) const { return header + (float) ((beat - viewStart) * perBeat); }
    double beatOf(float x) const { return viewStart + (x - header) / perBeat; }
    LightRunner& runner;
    int drag = -1;
    bool resizing = false, moveStart = false;
    double grab = 0;
};

struct Tile : juce::TextButton
{
    int code = 0;
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() < 6) return;
        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor(this))
            if (! c->isDragAndDropActive()) c->startDragging(code, this);
    }
};

struct ArrangePage : Page
{
    Timeline timeline;
    juce::OwnedArray<juce::TextButton> lanes;
    juce::OwnedArray<Tile> tiles;
    juce::TextButton generate { "KI-Show erzeugen" }, followButton { "Mitlaufen" }, clear { "Spuren leeren" }, exportButton { "Show speichern ..." }, importButton { "Show laden ..." };
    std::unique_ptr<juce::FileChooser> chooser;

    explicit ArrangePage(LightRunner& r) : Page(r), timeline(r)
    {
        add(*this, timeline);
        for (int i = 0; i < light::numLanes; ++i)
        {
            auto* b = lanes.add(new juce::TextButton(light::laneName(i))); add(*this, *b);
            b->onClick = [this, i] { timeline.brushLane = i; timeline.brushValue = 0; rebuild(); };
        }
        for (auto* b : { &generate, &followButton, &clear, &exportButton, &importButton }) add(*this, *b);
        generate.onClick = [this]
        {
            if (! runner.generateShow())
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "KI-Show", "Starte zuerst einen Titel im DJ MODE.");
            timeline.repaint();
        };
        followButton.onClick = [this] { timeline.follow = true; };
        clear.onClick = [this] { if (timeline.track.isNotEmpty()) { runner.engine.arrangements[timeline.track].clear(); runner.save(); timeline.repaint(); } };
        exportButton.onClick = [this] { choose(true); };
        importButton.onClick = [this] { choose(false); };
        rebuild();
    }
    void choose(bool saving)
    {
        chooser = std::make_unique<juce::FileChooser>(saving ? "Lichtshow speichern" : "Lichtshow laden",
                      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.luislight");
        const int flags = juce::FileBrowserComponent::canSelectFiles
                        | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode);
        chooser->launchAsync(flags, [this, saving](const juce::FileChooser& c)
        {
            const auto file = c.getResult();
            if (file == juce::File()) return;
            const bool ok = saving ? file.withFileExtension("luislight").replaceWithText(runner.engine.save())
                                   : file.getSize() < 5000000 && runner.engine.load(file.loadFileAsString());
            if (! ok) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Lichtshow", "Die Datei konnte nicht verarbeitet werden.");
            runner.save(); timeline.repaint();
        });
    }
    void rebuild()
    {
        tiles.clear();
        const int lane = timeline.brushLane;
        const int n = lane == light::SceneLane ? light::numScenes : lane == light::EffectLane ? light::numPatterns
                    : lane == light::ColourLane ? light::numPalettes : runner.engine.moveCount();
        for (int i = 0; i < std::min(n, 40); ++i)
        {
            auto* t = tiles.add(new Tile());
            t->setButtonText(timeline.valueName(lane, i));
            t->code = lane * 1000 + i;
            t->onClick = [this, i] { timeline.brushValue = i; refresh(); };
            add(*this, *t);
        }
        resized(); refresh();
    }
    void resized() override
    {
        headings.clear();
        auto r = getLocalBounds().reduced(10, 4);
        auto top = r.removeFromTop(32);
        for (auto* b : lanes) b->setBounds(top.removeFromLeft(110).reduced(2));
        for (auto* b : { &importButton, &exportButton, &clear, &followButton, &generate }) b->setBounds(top.removeFromRight(150).reduced(2));
        auto area = r.removeFromTop(64);
        const int perRow = 14;
        for (int i = 0; i < tiles.size(); ++i)
        {
            const int w = area.getWidth() / perRow;
            tiles[i]->setBounds(area.getX() + (i % perRow) * w, area.getY() + (i / perRow) * 30, w - 4, 28);
        }
        headings.push_back({ "Kachel auf eine Spur ziehen (oder anklicken und in die Spur klicken)  |  ziehen = verschieben, Rand = Start/Ende, Shift+Klick = Uebergang, Rechtsklick = loeschen", r.removeFromTop(22) });
        r.removeFromTop(2);
        timeline.setBounds(r);
    }
    void refresh() override
    {
        for (int i = 0; i < lanes.size(); ++i) mark(*lanes[i], timeline.brushLane == i, theme::cyan);
        for (int i = 0; i < tiles.size(); ++i) mark(*tiles[i], timeline.brushValue == i, Timeline::valueColour(timeline.brushLane, i));
        timeline.sync();
        timeline.repaint();
    }
    void reload() override { rebuild(); }
    void visibilityChanged() override { if (isVisible() && timeline.brushLane == light::MoveLane) rebuild(); }
};

// ---------------- MODULE: Effekt-Bibliothek / Feature-Manager ----------------
struct ModulePage : Page, private juce::ListBoxModel
{
    juce::ListBox list;
    juce::ComboBox filter;
    juce::TextEditor name, category;
    juce::TextButton toggle { "An / Aus" }, tryIt { "Ausprobieren" }, create { "Neu aus aktuellem Look" }, rename { "Name + Kategorie uebernehmen" },
                     remove { "Loeschen" }, exportButton { "Exportieren ..." }, importButton { "Importieren ..." };
    juce::Label help;
    std::vector<int> shown;
    std::unique_ptr<juce::FileChooser> chooser;

    explicit ModulePage(LightRunner& r) : Page(r)
    {
        add(*this, list); add(*this, filter); addAndMakeVisible(name); addAndMakeVisible(category);
        for (auto* b : { &toggle, &tryIt, &create, &rename, &remove, &exportButton, &importButton }) add(*this, *b);
        addAndMakeVisible(help);
        help.setText("Module sind reine Daten (Muster, Farbe, Bewegung).\nEs wird nie fremder Programmcode ausgefuehrt.\nDie KI nutzt nur eingeschaltete Module.", juce::dontSendNotification);
        help.setJustificationType(juce::Justification::topLeft);
        list.setModel(this);
        list.setRowHeight(22);
        list.setColour(juce::ListBox::backgroundColourId, theme::panel);
        name.setTextToShowWhenEmpty("Name", theme::dim);
        category.setTextToShowWhenEmpty("Kategorie (frei waehlbar)", theme::dim);
        filter.onChange = [this] { apply(); };
        toggle.onClick = [this] { if (auto* e = selected()) { e->enabled = ! e->enabled; done(); } };
        tryIt.onClick = [this]
        {
            if (auto* e = selected())
            {
                takeOver();
                auto& m = runner.engine.manual;
                m.pattern = e->pattern; m.colour = e->colour;
                if (e->palette >= 0) m.palette = e->palette;
                if (e->move >= 0) m.move = e->move;
            }
        };
        create.onClick = [this]
        {
            const auto& c = runner.engine.current;
            const auto title = name.getText().trim().isNotEmpty() ? name.getText().trim() : juce::String("Mein Effekt ") + juce::String((int) runner.engine.library.size() - 169);
            const auto group = category.getText().trim().isNotEmpty() ? category.getText().trim() : juce::String("EIGENE");
            runner.engine.library.push_back({ title, group, c.pattern, c.colour, c.palette, c.move, true, true });
            fill(); done();
        };
        rename.onClick = [this]
        {
            if (auto* e = selected(); e != nullptr && e->custom)
            {
                if (name.getText().trim().isNotEmpty()) e->name = name.getText().trim();
                if (category.getText().trim().isNotEmpty()) e->category = category.getText().trim();
                fill(); done();
            }
        };
        remove.onClick = [this]
        {
            if (auto* e = selected(); e != nullptr && e->custom)
            {
                runner.engine.library.erase(runner.engine.library.begin() + shown[(size_t) list.getSelectedRow()]);
                runner.engine.ai.history.clear();
                fill(); done();
            }
        };
        exportButton.onClick = [this] { choose(true); };
        importButton.onClick = [this] { choose(false); };
        fill();
    }
    void choose(bool saving) // Modulpaket: nur die eigenen Module
    {
        chooser = std::make_unique<juce::FileChooser>(saving ? "Module exportieren" : "Module importieren",
                      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.luismodule");
        const int flags = juce::FileBrowserComponent::canSelectFiles
                        | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode);
        chooser->launchAsync(flags, [this, saving](const juce::FileChooser& c)
        {
            const auto file = c.getResult();
            if (file == juce::File()) return;
            if (saving) file.withFileExtension("luismodule").replaceWithText(runner.engine.exportModules());
            else
            {
                const int n = file.getSize() < 1000000 ? runner.engine.importModules(file.loadFileAsString()) : 0;
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Module", juce::String(n) + " Module importiert (nur Daten, kein Code).");
                fill(); done();
            }
        });
    }
    light::Entry* selected()
    {
        const int row = list.getSelectedRow();
        return row >= 0 && row < (int) shown.size() && shown[(size_t) row] < (int) runner.engine.library.size() ? &runner.engine.library[(size_t) shown[(size_t) row]] : nullptr;
    }
    void done() { runner.save(); list.repaint(); }
    void reload() override { fill(); }
    void fill()
    {
        const auto before = filter.getText();
        juce::StringArray groups { "Alle" };
        for (auto& e : runner.engine.library) groups.addIfNotAlreadyThere(e.category);
        filter.clear(juce::dontSendNotification);
        filter.addItemList(groups, 1);
        filter.setSelectedId(std::max(0, groups.indexOf(before)) + 1, juce::dontSendNotification);
        apply();
    }
    void apply()
    {
        shown.clear();
        for (int i = 0; i < (int) runner.engine.library.size(); ++i)
            if (filter.getSelectedId() <= 1 || runner.engine.library[(size_t) i].category == filter.getText()) shown.push_back(i);
        list.updateContent(); list.repaint();
    }
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool isSelected) override
    {
        if (row >= (int) shown.size() || shown[(size_t) row] >= (int) runner.engine.library.size()) return;
        const auto& e = runner.engine.library[(size_t) shown[(size_t) row]];
        if (isSelected) g.fillAll(theme::violet);
        g.setColour(e.enabled ? juce::Colour(0xff3cc45a) : theme::outline);
        g.fillEllipse(8, h / 2.0f - 4, 8, 8);
        g.setColour(e.enabled ? theme::text : theme::dim);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText(e.name, 26, 0, w - 160, h, juce::Justification::centredLeft);
        g.setColour(theme::dim);
        g.drawText(e.category + (e.custom ? "  (eigen)" : ""), w - 140, 0, 130, h, juce::Justification::centredRight);
    }
    void listBoxItemClicked(int, const juce::MouseEvent&) override { if (auto* e = selected()) { name.setText(e->name, false); category.setText(e->category, false); } }
    void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override { tryIt.onClick(); }
    void resized() override
    {
        headings.clear();
        auto r = getLocalBounds().reduced(10, 4);
        auto right = r.removeFromRight(300);
        r.removeFromRight(12);
        auto top = r.removeFromTop(30);
        filter.setBounds(top.removeFromLeft(220).reduced(2));
        list.setBounds(r.withTrimmedTop(4));
        name.setBounds(right.removeFromTop(30).reduced(2));
        category.setBounds(right.removeFromTop(30).reduced(2));
        for (auto* b : { &toggle, &tryIt, &create, &rename, &remove, &exportButton, &importButton }) b->setBounds(right.removeFromTop(31).reduced(2));
        help.setBounds(right);
    }
};

// ---------------- DMX und Lampen ----------------
struct DmxPage : Page
{
    juce::ComboBox mode, shownUniverse;
    juce::TextEditor target, universe, patch, testChannel;
    juce::TextButton apply { "Uebernehmen" }, mine { "Meine Lampen" }, demo { "Demo-Anlage" };
    juce::ComboBox spotType, headType;
    juce::ToggleButton solo { "nur Testkanal" };
    juce::TextEditor wheel, goboValues;
    juce::Slider testValue;
    juce::Label testLabel, help, status;
    juce::Rectangle<int> monitor;

    explicit DmxPage(LightRunner& r) : Page(r)
    {
        mode.addItemList({ "DMX aus (nur Vorschau)", "Art-Net  (auch an QLC+)", "sACN / E1.31", "Enttec DMX USB Pro / DMXking", "Open DMX USB (FTDI)", "uDMX (WinUSB-Treiber)" }, 1);
        mode.setSelectedId(runner.dmxMode + 1, juce::dontSendNotification);
        for (int i = 1; i <= light::numUniverses; ++i) shownUniverse.addItem("Monitor: Universe " + juce::String(i), i);
        shownUniverse.setSelectedId(1, juce::dontSendNotification);
        add(*this, mode); add(*this, shownUniverse);
        for (int i = 0; i < light::numSpotProfiles; ++i) spotType.addItem(light::spotProfile(i).name, i + 1);
        for (int i = 0; i < light::numHeadProfiles; ++i) headType.addItem(light::headProfile(i).name, i + 1);
        spotType.setSelectedId(1, juce::dontSendNotification); headType.setSelectedId(1, juce::dontSendNotification);
        add(*this, spotType); add(*this, headType); add(*this, solo); addAndMakeVisible(wheel);
        wheel.setText(runner.engine.wheelText, false);
        wheel.onTextChange = [this] { runner.engine.setWheel(wheel.getText()); };
        addAndMakeVisible(goboValues);
        goboValues.setText(runner.engine.goboText, false);
        goboValues.onTextChange = [this] { runner.engine.setGobos(goboValues.getText()); };
        solo.onClick = [this] { runner.engine.testSolo = solo.getToggleState(); };
        for (auto* e : { &target, &universe, &patch, &testChannel }) addAndMakeVisible(e);
        for (auto* b : { &apply, &mine, &demo }) add(*this, *b);
        target.setTextToShowWhenEmpty("IP (leer = alle) bzw. COM-Port", theme::dim);
        target.setText(runner.target, false);
        universe.setText(juce::String(runner.universe), false);
        universe.setInputRestrictions(5, "0123456789");
        testChannel.setInputRestrictions(3, "0123456789");
        testChannel.setTextToShowWhenEmpty("Kanal", theme::dim);
        patch.setMultiLine(true); patch.setReturnKeyStartsNewLine(true);
        showPatch();
        help.setText("Art-Net Startuniverse 0, sACN ab 1.\nUSB sendet nur Universe 1.\n\nQLC+ auf demselben PC: Art-Net, IP 127.0.0.1\n(damit geht jedes Interface, das QLC+ kann).\n\n"
                     "Zeile: [Universe.]Adresse Belegung\nP/p Pan  T/t Tilt  D Dimmer  S Strobe\nC Farbrad, O Gobo, R G B W A\n0 frei, =255 fest. Head dunkel?\n=255 (Shutter) aendern.", juce::dontSendNotification);
        help.setJustificationType(juce::Justification::topLeft);
        help.setFont(juce::FontOptions(12.0f));
        addAndMakeVisible(help); addAndMakeVisible(status);
        slider(*this, testValue, testLabel, "KANALTEST (Wert) - findet heraus, was ein Kanal macht", 0, 255, 1, 0);
        testValue.onValueChange = [this] { updateTest(); };
        testChannel.onTextChange = [this] { updateTest(); };
        apply.onClick = [this] { commit(); };
        mode.onChange = [this] { commit(); };
        shownUniverse.onChange = [this] { updateTest(); repaint(); };
        mine.onClick = [this] { patch.setText(light::userPatch(spotType.getSelectedId() - 1, headType.getSelectedId() - 1), false); commit(); };
        demo.onClick = [this] { patch.setText(light::demoPatch(), false); };
    }
    void updateTest()
    {
        auto& e = runner.engine;
        e.testUniverse = shownUniverse.getSelectedId();
        e.testChannel = testValue.getValue() > 0 ? testChannel.getText().getIntValue() : 0;
        e.testValue = (int) testValue.getValue();
    }
    void reload() override { showPatch(); }
    void showPatch() { patch.setText(light::writePatch(runner.engine.fixtures), false); }
    void commit()
    {
        const auto lines = juce::StringArray::fromLines(patch.getText().trim());
        const auto fixtures = light::parsePatch(patch.getText());
        if ((int) fixtures.size() != lines.size())
        {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Lampen", "Mindestens eine Zeile ist ungueltig - nichts geaendert.");
            return;
        }
        if (light::writePatch(fixtures) != light::writePatch(runner.engine.fixtures)) runner.engine.held.clear();
        runner.engine.fixtures = fixtures;
        showPatch();
        runner.configure(mode.getSelectedId() - 1, target.getText(), universe.getText().getIntValue());
    }
    void paint(juce::Graphics& g) override
    {
        Page::paint(g);
        const auto& u = runner.engine.dmx[(size_t) juce::jlimit(1, light::numUniverses, shownUniverse.getSelectedId()) - 1];
        const float w = monitor.getWidth() / 32.0f, h = monitor.getHeight() / 16.0f;
        g.setFont(juce::FontOptions(10.0f));
        for (int c = 0; c < 512; ++c)
        {
            const juce::Rectangle<float> cell(monitor.getX() + (c % 32) * w, monitor.getY() + (c / 32) * h, w - 1, h - 1);
            g.setColour(theme::panel.interpolatedWith(theme::cyan, u[(size_t) c] / 255.0f)); g.fillRect(cell);
            if (c % 32 == 0 || u[(size_t) c] > 0) { g.setColour(theme::text); g.drawText(u[(size_t) c] > 0 ? juce::String((int) u[(size_t) c]) : juce::String(c + 1), cell, juce::Justification::centred); }
        }
    }
    void resized() override
    {
        headings.clear();
        auto r = getLocalBounds().reduced(10, 4);
        auto a = r.removeFromLeft(300);
        r.removeFromLeft(14);
        auto b = r.removeFromLeft(280);
        r.removeFromLeft(14);
        heading(a, "AUSGABE");
        mode.setBounds(a.removeFromTop(30).reduced(2));
        target.setBounds(a.removeFromTop(30).reduced(2));
        auto row = a.removeFromTop(30);
        headings.push_back({ "START-UNIVERSE", row.removeFromLeft(130).withTrimmedBottom(7) });
        universe.setBounds(row.removeFromLeft(80).reduced(2));
        status.setBounds(a.removeFromTop(26));
        help.setBounds(a);
        heading(b, "LAMPEN (PATCH)");
        auto buttons = b.removeFromBottom(32);
        apply.setBounds(buttons.removeFromLeft(100).reduced(2)); mine.setBounds(buttons.removeFromLeft(110).reduced(2)); demo.setBounds(buttons.reduced(2));
        headings.push_back({ "SPOT 7 CH  +  HEAD 11 CH", b.removeFromTop(16) });
        spotType.setBounds(b.removeFromTop(28).reduced(2));
        headType.setBounds(b.removeFromTop(28).reduced(2));
        auto extra = b.removeFromBottom(92);
        headings.push_back({ "FARBRAD-WERTE (Head mit Farbrad)", extra.removeFromTop(18) });
        wheel.setBounds(extra.removeFromTop(26).reduced(2, 0));
        headings.push_back({ "GOBO-WERTE (erster = offen)", extra.removeFromTop(20) });
        goboValues.setBounds(extra.removeFromTop(26).reduced(2, 0));
        patch.setBounds(b.reduced(2));
        auto head = r.removeFromTop(30);
        shownUniverse.setBounds(head.removeFromLeft(200).reduced(2));
        solo.setBounds(head.removeFromRight(130));
        auto test = r.removeFromBottom(48);
        testChannel.setBounds(test.removeFromLeft(70).withTrimmedTop(16).reduced(2));
        sliderRow(test, testLabel, testValue);
        monitor = r.reduced(0, 4);
    }
    void refresh() override
    {
        status.setText(runner.output.status(), juce::dontSendNotification);
        if (mode.getSelectedId() != runner.dmxMode + 1) // automatisch erkanntes Interface
        {
            mode.setSelectedId(runner.dmxMode + 1, juce::dontSendNotification);
            target.setText(runner.target, false);
        }
        repaint(monitor);
    }
};

// ---------------- PADS: HOT CUE zuweisen und Funktionen einstellen ----------------
struct PadPage : Page
{
    juce::Label assigned[3], signal, help, hzLabel, levelLabel;
    juce::TextButton learn[3], remove[3], test[3];
    juce::ToggleButton sync { "Im Takt der Musik" };
    juce::ComboBox perBeat, beats;
    juce::Slider hz, level;
    static int action(int i) { const int a[] { MidiMapper::LightBlackout, MidiMapper::LightStrobe, MidiMapper::LightDrop }; return a[i]; }

    explicit PadPage(LightRunner& r) : Page(r)
    {
        const char* names[] { "BLACKOUT an/aus", "STROBE an/aus", "DROP BOOST an/aus" };
        for (int i = 0; i < 3; ++i)
        {
            learn[i].setButtonText("Pad zuweisen"); remove[i].setButtonText("Entfernen"); test[i].setButtonText(names[i]);
            for (auto* b : { &learn[i], &remove[i], &test[i] }) add(*this, *b);
            addAndMakeVisible(assigned[i]);
            learn[i].onClick = [this, i] { if (runner.midi.learn) runner.midi.learn(action(i)); };
            remove[i].onClick = [this, i] { if (runner.midi.clear) runner.midi.clear(action(i)); };
        }
        test[0].onClick = [this] { runner.engine.toggleBlackout(); };
        test[1].onClick = [this] { runner.engine.toggleStrobe(); };
        test[2].onClick = [this] { runner.engine.triggerDrop(); };
        auto& p = runner.engine.pads;
        add(*this, sync); add(*this, perBeat); add(*this, beats);
        sync.setToggleState(p.strobeSync, juce::dontSendNotification);
        sync.onClick = [this] { runner.engine.pads.strobeSync = sync.getToggleState(); runner.save(); };
        for (int n : { 1, 2, 4, 8 }) perBeat.addItem(juce::String(n) + " Blitze pro Beat", n);
        perBeat.setSelectedId(p.strobePerBeat, juce::dontSendNotification);
        perBeat.onChange = [this] { runner.engine.pads.strobePerBeat = perBeat.getSelectedId(); runner.save(); };
        beats.addItem("Bis ich nochmal druecke", 1000);
        for (int n : { 8, 16, 32 }) beats.addItem(juce::String(n) + " Beats lang (" + juce::String(n / 4) + " Takte)", n);
        beats.setSelectedId(p.dropBeats == 0 ? 1000 : p.dropBeats, juce::dontSendNotification);
        beats.onChange = [this] { runner.engine.pads.dropBeats = beats.getSelectedId() == 1000 ? 0 : beats.getSelectedId(); runner.save(); };
        slider(*this, hz, hzLabel, "TEMPO ohne Takt (Blitze pro Sekunde)", 1, 12, 0.5, p.strobeHz);
        slider(*this, level, levelLabel, "STROBE-INTENSITAET", 0, 1, 0, p.strobeLevel);
        hz.onValueChange = [this] { runner.engine.pads.strobeHz = (float) hz.getValue(); };
        level.onValueChange = [this] { runner.engine.pads.strobeLevel = (float) level.getValue(); };
        addAndMakeVisible(signal); addAndMakeVisible(help);
        help.setJustificationType(juce::Justification::topLeft);
        help.setText("Controller auf Pad-Modus HOT CUE stellen, \"Pad zuweisen\" klicken, Pad druecken.\n"
                     "Pads: BLACKOUT und STROBE nur solange gehalten, DROP BOOST: druecken = an, nochmal = aus.\n"
                     "Nur das zugewiesene Pad wird zur Licht-Taste, alle anderen behalten ihre DJ-Funktion.\n"
                     "Mit \"Entfernen\" ist es wieder ein normales Hot Cue. Shift + Pad bleibt unveraendert.", juce::dontSendNotification);
    }
    void resized() override
    {
        headings.clear();
        auto r = getLocalBounds().reduced(10, 4);
        auto left = r.removeFromLeft(std::min(720, r.getWidth() * 3 / 5));
        r.removeFromLeft(20);
        const char* titles[] { "HOT CUE LIGHT 1  -  BLACKOUT", "HOT CUE LIGHT 2  -  STROBE", "HOT CUE LIGHT 3  -  DROP BOOST" };
        for (int i = 0; i < 3; ++i)
        {
            heading(left, titles[i]);
            auto row = left.removeFromTop(36);
            test[i].setBounds(row.removeFromLeft(190).reduced(2));
            remove[i].setBounds(row.removeFromRight(100).reduced(2));
            learn[i].setBounds(row.removeFromRight(140).reduced(2));
            assigned[i].setBounds(row.reduced(8, 0));
            left.removeFromTop(8);
        }
        signal.setBounds(left.removeFromTop(28));
        help.setBounds(left);
        heading(r, "STROBE");
        sync.setBounds(r.removeFromTop(30));
        perBeat.setBounds(r.removeFromTop(30).reduced(2));
        sliderRow(r, hzLabel, hz);
        sliderRow(r, levelLabel, level);
        r.removeFromTop(16);
        heading(r, "DROP BOOST");
        beats.setBounds(r.removeFromTop(30).reduced(2));
    }
    void refresh() override
    {
        const int waiting = runner.midi.learning ? runner.midi.learning() : -1;
        for (int i = 0; i < 3; ++i)
        {
            assigned[i].setText(waiting == action(i) ? juce::String("Jetzt Pad druecken ...") : runner.midi.describe ? runner.midi.describe(action(i)) : juce::String(), juce::dontSendNotification);
            mark(learn[i], waiting == action(i), theme::cyan);
        }
        mark(test[0], runner.engine.dark(), theme::pink);
        mark(test[1], runner.engine.strobing(), juce::Colour(0xffb8b8bd));
        mark(test[2], runner.engine.boostOn, juce::Colour(0xffc78a1e));
        signal.setText("Letztes MIDI-Signal: " + (runner.midi.lastSignal ? runner.midi.lastSignal() : juce::String()), juce::dontSendNotification);
    }
};


// ---------------- MANUELL: jede Lampe selbst steuern ----------------
struct XyPad : juce::Component
{
    std::function<void(float, float)> onMove;
    juce::Point<float> at { 0.5f, 0.5f };
    void mouseDown(const juce::MouseEvent& e) override { mouseDrag(e); }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        at = { juce::jlimit(0.0f, 1.0f, e.position.x / getWidth()), juce::jlimit(0.0f, 1.0f, e.position.y / getHeight()) };
        if (onMove) onMove(at.x, at.y);
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff050506));
        g.setColour(theme::outline); g.drawRect(getLocalBounds());
        g.drawHorizontalLine(getHeight() / 2, 0, (float) getWidth()); g.drawVerticalLine(getWidth() / 2, 0, (float) getHeight());
        g.setColour(theme::cyan); g.fillEllipse(juce::Rectangle<float>(14, 14).withCentre({ at.x * getWidth(), at.y * getHeight() }));
        g.setColour(theme::dim); g.setFont(juce::FontOptions(10.0f)); g.drawText("PAN / TILT", getLocalBounds().reduced(4), juce::Justification::topLeft);
    }
};
inline juce::Colour swatch(int i)
{
    const juce::uint32 c[] { 0xffff0000, 0xffff8000, 0xffffee00, 0xff00ff00, 0xff00ffee, 0xff0030ff, 0xffff00a0, 0xffffffff };
    return juce::Colour(c[i]);
}
struct Strip : juce::Component
{
    LightRunner& runner;
    const int index; // -1 = alle Lampen
    juce::Slider dimmer;
    juce::TextButton colours[8], release { "FREI (KI)" };
    XyPad xy;
    juce::ComboBox gobo;
    bool hasColour = false, hasPosition = false, hasGobo = false;

    void each(const std::function<void(int)>& fn)
    {
        if (index >= 0) fn(index);
        else for (int i = 0; i < (int) runner.engine.fixtures.size(); ++i) fn(i);
    }
    Strip(LightRunner& r, int i) : runner(r), index(i)
    {
        each([this](int k) { auto& f = runner.engine.fixtures[(size_t) k]; hasColour |= f.has('R') || f.has('G') || f.has('B') || f.has('C');
                             hasPosition |= f.moving(); hasGobo |= f.has('O'); });
        dimmer.setSliderStyle(juce::Slider::LinearVertical);
        dimmer.setTextBoxStyle(juce::Slider::TextBoxBelow, true, 50, 16);
        dimmer.setRange(0, 100, 1);
        dimmer.onValueChange = [this] { each([this](int k) { runner.engine.holdDimmer(k, (float) dimmer.getValue() / 100.0f); }); };
        add(*this, dimmer);
        for (int c = 0; c < 8; ++c)
        {
            colours[c].setColour(juce::TextButton::buttonColourId, swatch(c));
            colours[c].onClick = [this, c] { each([this, c](int k) { runner.engine.holdColour(k, swatch(c)); }); };
            if (hasColour) add(*this, colours[c]);
        }
        xy.onMove = [this](float p, float t) { each([this, p, t](int k) { runner.engine.holdPosition(k, p, t); }); };
        if (hasPosition) add(*this, xy);
        gobo.addItem("Gobo: offen", 1);
        for (int n = 1; n <= 7; ++n) gobo.addItem("Gobo " + juce::String(n), n + 1);
        gobo.setTextWhenNothingSelected("Gobo ...");
        gobo.onChange = [this] { each([this](int k) { runner.engine.holdGobo(k, gobo.getSelectedId() - 1); }); };
        if (hasGobo) add(*this, gobo);
        release.onClick = [this] { each([this](int k) { runner.engine.release(k); }); if (index < 0) runner.engine.held.clear(); dimmer.setValue(0, juce::dontSendNotification); gobo.setSelectedId(0, juce::dontSendNotification); };
        add(*this, release);
        sync();
    }
    void sync() // von Hand gehaltene Werte anzeigen
    {
        if (index < 0 || index >= (int) runner.engine.fixtures.size() || dimmer.isMouseButtonDown()) return;
        const auto& f = runner.engine.fixtures[(size_t) index];
        for (size_t c = 0; c < f.channels.size(); ++c)
        {
            const auto it = runner.engine.held.find(f.universe * 1000 + f.address + (int) c);
            if (it == runner.engine.held.end()) continue;
            if (f.channels[c].type == 'D') dimmer.setValue(it->second / 2.55, juce::dontSendNotification);
            else if (f.channels[c].type == 'P') xy.at.x = it->second / 255.0f;
            else if (f.channels[c].type == 'T') xy.at.y = it->second / 255.0f;
        }
    }
    juce::String title() const
    {
        if (index < 0) return "ALLE LAMPEN";
        if (index >= (int) runner.engine.fixtures.size()) return {};
        const auto& f = runner.engine.fixtures[(size_t) index];
        return (f.name.isNotEmpty() ? f.name : "Lampe " + juce::String(index + 1)) + "  (" + juce::String(f.address) + ")";
    }
    void paint(juce::Graphics& g) override
    {
        const bool held = index >= 0 && index < (int) runner.engine.fixtures.size() && runner.engine.isHeld(index, "DRGBWACOPpTt");
        g.setColour(theme::panel); g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2), 6);
        g.setColour(held ? theme::cyan : theme::outline); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(2), 6, held ? 2.0f : 1.0f);
        g.setColour(theme::text); g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        g.drawFittedText(title(), getLocalBounds().reduced(8, 4).removeFromTop(20), juce::Justification::centred, 1);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced(8);
        r.removeFromTop(22);
        release.setBounds(r.removeFromBottom(30));
        r.removeFromBottom(6);
        if (hasGobo) { gobo.setBounds(r.removeFromBottom(26)); r.removeFromBottom(6); }
        if (hasPosition) { xy.setBounds(r.removeFromBottom(std::min(110, r.getHeight() / 3))); r.removeFromBottom(6); }
        if (hasColour)
        {
            auto area = r.removeFromBottom(60);
            for (int c = 0; c < 8; ++c) colours[c].setBounds(area.getX() + (c % 4) * area.getWidth() / 4, area.getY() + (c / 4) * 30, area.getWidth() / 4 - 4, 26);
            r.removeFromBottom(6);
        }
        dimmer.setBounds(r);
    }
};
struct ManualPage : Page
{
    juce::Viewport view;
    juce::Component holder;
    juce::OwnedArray<Strip> strips;
    juce::TextButton all { "Alles wieder der KI ueberlassen" }, addLamp { "+ Lampe hinzufuegen" };
    juce::String built;

    explicit ManualPage(LightRunner& r) : Page(r)
    {
        add(*this, view); add(*this, all); add(*this, addLamp);
        view.setViewedComponent(&holder, false);
        all.onClick = [this] { runner.engine.held.clear(); reload(); };
        addLamp.onClick = [this] { if (runner.onOpenPage) runner.onOpenPage(true); };
    }
    void reload() override { built.clear(); rebuild(); }
    void rebuild()
    {
        const auto now = light::writePatch(runner.engine.fixtures);
        if (now == built && ! strips.isEmpty()) return;
        built = now;
        strips.clear();
        for (int i = -1; i < (int) runner.engine.fixtures.size(); ++i) holder.addAndMakeVisible(strips.add(new Strip(runner, i)));
        layout();
    }
    void layout()
    {
        const int w = juce::jlimit(170, 240, view.getWidth() / std::max(1, strips.size()));
        const int h = view.getHeight() - view.getScrollBarThickness();
        holder.setSize(w * strips.size(), h);
        for (int i = 0; i < strips.size(); ++i) strips[i]->setBounds(i * w, 0, w, h);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced(10, 4);
        auto top = r.removeFromTop(32);
        addLamp.setBounds(top.removeFromRight(190).reduced(2));
        all.setBounds(top.removeFromRight(260).reduced(2));
        headings.clear();
        headings.push_back({ "Fader = Helligkeit, Farbe antippen, Kopf im Feld ziehen. Blauer Rahmen = von Hand, FREI = wieder KI.", top });
        view.setBounds(r.withTrimmedTop(4));
        rebuild();
        layout();
    }
    void refresh() override { rebuild(); for (auto* s : strips) { s->sync(); s->repaint(); } }
};

// ---------------- LAMPEN: aus der QLC+-Bibliothek hinzufuegen ----------------
struct LampList : juce::ListBoxModel
{
    std::function<int()> count;
    std::function<juce::String(int)> left, right;
    std::function<void()> changed, open;
    int getNumRows() override { return count(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row >= count()) return;
        if (selected) g.fillAll(theme::violet);
        g.setColour(theme::text); g.setFont(juce::FontOptions(13.5f));
        g.drawText(left(row), 8, 0, w - 150, h, juce::Justification::centredLeft);
        g.setColour(theme::dim);
        g.drawText(right(row), w - 140, 0, 132, h, juce::Justification::centredRight);
    }
    void selectedRowsChanged(int) override { if (changed) changed(); }
    void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override { if (open) open(); }
};
struct LampPage : Page
{
    juce::TextEditor search, address, universe;
    juce::ListBox found, mine;
    LampList foundModel, mineModel;
    juce::ComboBox mode, amount;
    juce::TextButton insert { "HINZUFUEGEN" }, spot { "+ mein Spot (7 CH)" }, head { "+ mein Moving Head (11 CH)" },
                     remove { "Entfernen" }, rig { "Meine 3 Lampen" }, empty { "Alle entfernen" }, move { "Adresse aendern" };
    juce::Label info;
    std::vector<int> results;

    explicit LampPage(LightRunner& r) : Page(r)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &search, &address, &universe }) addAndMakeVisible(c);
        for (auto* c : std::initializer_list<juce::Component*> { &found, &mine, &mode, &amount, &insert, &spot, &head, &remove, &rig, &empty, &move }) add(*this, *c);
        addAndMakeVisible(info);
        search.setTextToShowWhenEmpty("Suchen, z.B. \"stairville par\" oder \"moving head 60\"", theme::dim);
        address.setTextToShowWhenEmpty("auto", theme::dim);
        address.setInputRestrictions(3, "0123456789");
        universe.setText("1", false);
        universe.setInputRestrictions(1, "1234");
        for (int i = 1; i <= 16; ++i) amount.addItem(juce::String(i) + " x", i);
        amount.setSelectedId(1, juce::dontSendNotification);
        foundModel.count = [this] { return (int) results.size(); };
        foundModel.left = [this](int i) { const auto& l = runner.library()[(size_t) results[(size_t) i]]; return l.maker.replaceCharacter('_', ' ') + "  -  " + l.model; };
        foundModel.right = [this](int i) { return runner.library()[(size_t) results[(size_t) i]].type; };
        foundModel.changed = [this] { fillModes(); };
        foundModel.open = [this] { addFromLibrary(); };
        mineModel.count = [this] { return (int) runner.engine.fixtures.size(); };
        mineModel.left = [this](int i) { const auto& f = runner.engine.fixtures[(size_t) i]; return f.name.isNotEmpty() ? f.name : juce::String("Lampe ") + juce::String(i + 1); };
        mineModel.right = [this](int i) { const auto& f = runner.engine.fixtures[(size_t) i];
                                          return "U" + juce::String(f.universe) + "  Adr. " + juce::String(f.address) + " (" + juce::String((int) f.channels.size()) + " CH)"; };
        for (auto* l : { &found, &mine }) { l->setColour(juce::ListBox::backgroundColourId, theme::panel); l->setRowHeight(24); }
        found.setModel(&foundModel); mine.setModel(&mineModel);
        search.onTextChange = [this] { doSearch(); };
        insert.onClick = [this] { addFromLibrary(); };
        spot.onClick = [this] { addLamps("Spot", light::spotProfile(0).map, 1); };
        head.onClick = [this] { addLamps("Moving Head", light::headProfile(0).map, 1); };
        remove.onClick = [this] { runner.engine.removeFixture(mine.getSelectedRow()); changed(); };
        rig.onClick = [this] { runner.engine.held.clear(); runner.engine.fixtures = light::parsePatch(light::userPatch(0, 0)); runner.engine.poses.clear(); changed(); };
        empty.onClick = [this] { runner.engine.held.clear(); runner.engine.fixtures.clear(); runner.engine.poses.clear(); changed(); };
        move.onClick = [this]
        {
            const int row = mine.getSelectedRow(), a = address.getText().getIntValue();
            auto& f = runner.engine.fixtures;
            if (row < 0 || row >= (int) f.size() || a < 1 || a + (int) f[(size_t) row].channels.size() - 1 > 512)
            { info.setText("Rechts eine Lampe markieren und eine gueltige Adresse eintragen.", juce::dontSendNotification); return; }
            runner.engine.release(row);
            f[(size_t) row].address = a;
            f[(size_t) row].universe = juce::jlimit(1, light::numUniverses, universe.getText().getIntValue());
            changed();
        };
    }
    void changed() { runner.save(); mine.updateContent(); mine.repaint(); }
    void reload() override { mine.updateContent(); mine.repaint(); }
    void doSearch()
    {
        results = light::searchLibrary(runner.library(), search.getText());
        found.updateContent(); found.deselectAllRows(); found.repaint();
        if (results.size() == 1) found.selectRow(0);
        info.setText(juce::String((int) results.size()) + " Lampen gefunden", juce::dontSendNotification);
    }
    void fillModes()
    {
        mode.clear(juce::dontSendNotification);
        const int row = found.getSelectedRow();
        if (row < 0 || row >= (int) results.size()) return;
        const auto& lamp = runner.library()[(size_t) results[(size_t) row]];
        for (int i = 0; i < (int) lamp.modes.size(); ++i)
            mode.addItem(lamp.modes[(size_t) i].name + "  (" + juce::String((int) light::parseMap(lamp.modes[(size_t) i].map).size()) + " Kanaele)", i + 1);
        mode.setSelectedId(1, juce::dontSendNotification);
    }
    void addFromLibrary()
    {
        const int row = found.getSelectedRow(), m = mode.getSelectedId() - 1;
        if (row < 0 || row >= (int) results.size() || m < 0) { info.setText("Erst links eine Lampe anklicken.", juce::dontSendNotification); return; }
        const auto& lamp = runner.library()[(size_t) results[(size_t) row]];
        addLamps(lamp.model, lamp.modes[(size_t) m].map, amount.getSelectedId());
    }
    void addLamps(const juce::String& name, const juce::String& map, int count)
    {
        auto& f = runner.engine.fixtures;
        const int length = (int) light::parseMap(map).size(), u = juce::jlimit(1, light::numUniverses, universe.getText().getIntValue());
        int wanted = address.getText().getIntValue(), added = 0;
        for (int i = 0; i < count && length > 0 && f.size() < 64; ++i)
        {
            int a = wanted > 0 ? wanted : light::nextFreeAddress(f, u, length);
            if (a <= 0 || a + length - 1 > 512) break;
            int same = 1;
            for (auto& other : f) if (other.name.startsWith(name)) ++same;
            light::Fixture fixture;
            if (! light::parseFixture(juce::String(u) + "." + juce::String(a) + " " + map + " #" + name + " " + juce::String(same), fixture)) break;
            f.push_back(fixture);
            if (wanted > 0) wanted += length;
            ++added;
        }
        info.setText(added > 0 ? juce::String(added) + " x " + name + " hinzugefuegt - an der Lampe die angezeigte Adresse einstellen."
                               : juce::String("Kein Platz in diesem Universe."), juce::dontSendNotification);
        changed();
    }
    void visibilityChanged() override
    {
        if (! isVisible()) return;
        if (results.empty() && search.isEmpty()) doSearch();
        reload();
    }
    void resized() override
    {
        headings.clear();
        auto r = getLocalBounds().reduced(10, 4);
        auto right = r.removeFromRight(r.getWidth() * 2 / 5);
        r.removeFromRight(14);
        heading(r, "LAMPENBIBLIOTHEK (QLC+)");
        search.setBounds(r.removeFromTop(30).reduced(2));
        info.setBounds(r.removeFromBottom(24));
        auto quick = r.removeFromBottom(34);
        spot.setBounds(quick.removeFromLeft(quick.getWidth() / 2).reduced(2)); head.setBounds(quick.reduced(2));
        auto row = r.removeFromBottom(34);
        insert.setBounds(row.removeFromRight(160).reduced(2));
        amount.setBounds(row.removeFromRight(70).reduced(2));
        mode.setBounds(row.reduced(2));
        found.setBounds(r.reduced(2));
        heading(right, "MEINE LAMPEN");
        auto buttons = right.removeFromBottom(34);
        const int w = buttons.getWidth() / 3;
        remove.setBounds(buttons.removeFromLeft(w).reduced(2)); rig.setBounds(buttons.removeFromLeft(w).reduced(2)); empty.setBounds(buttons.reduced(2));
        auto where = right.removeFromBottom(34);
        headings.push_back({ "Adresse", where.removeFromLeft(66).withTrimmedBottom(9) });
        address.setBounds(where.removeFromLeft(70).reduced(2));
        headings.push_back({ "Universe", where.removeFromLeft(76).withTrimmedBottom(9) });
        universe.setBounds(where.removeFromLeft(44).reduced(2));
        move.setBounds(where.reduced(2));
        mine.setBounds(right.reduced(2));
    }
};

}
