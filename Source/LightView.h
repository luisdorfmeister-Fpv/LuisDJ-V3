#pragma once
#include "LightPages.h"

static constexpr int numPages = 8;

class LightView : public juce::Component, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit LightView(LightRunner& r) : runner(r), stage(r), live(r), movement(r), arrange(r), modules(r), dmx(r), padPage(r), manualPage(r), lampPage(r)
    {
        lightui::add(*this, stage);
        for (auto* p : pages()) addChildComponent(p);
        const char* names[] { "EFFEKTE + FARBEN", "BEWEGUNG", "ARRANGEMENT", "MODULE", "DMX", "PADS + MIDI", "MANUELL", "+ LAMPEN" };
        for (int i = 0; i < numPages; ++i) { tabs[i].setButtonText(names[i]); lightui::add(*this, tabs[i]); tabs[i].onClick = [this, i] { showPage(i); }; }
        for (auto* b : { &undo, &redo, &blackout, &strobe, &drop, &next, &preview }) lightui::add(*this, *b);
        undo.onClick = [this] { runner.undo(); };
        redo.onClick = [this] { runner.redo(); };
        runner.onStateChanged = [this] { for (auto* p : pages()) p->reload(); stage.repaint(); };
        blackout.onClick = [this] { runner.engine.toggleBlackout(); };
        strobe.onClick = [this] { runner.engine.toggleStrobe(); };
        drop.onClick = [this] { runner.engine.triggerDrop(); };
        next.onClick = [this]
        {
            auto& e = runner.engine;
            if (e.aiOn) e.ai.choose(e.library);
            else { manualScene = (manualScene + 1) % (light::numScenes - 1); e.manual = light::sceneLook(manualScene); }
        };
        preview.onClick = [this] { show3d = ! show3d; stage.setVisible(show3d); resized(); };
        stage.onMoved = [this] { dmx.showPatch(); };
        addAndMakeVisible(info);
        info.setFont(juce::FontOptions(16.0f, juce::Font::bold));
        info.setColour(juce::Label::textColourId, theme::text);
        showPage(0);
        startTimerHz(30);
    }

    void showPage(int i)
    {
        page = i;
        auto all = pages();
        for (int k = 0; k < numPages; ++k) { all[(size_t) k]->setVisible(k == i); lightui::mark(tabs[k], k == i, theme::cyan); }
        resized();
    }
    void openManual() { showPage(6); }
    void openLamps() { showPage(7); }
    void paint(juce::Graphics& g) override { g.fillAll(theme::bg); }
    void resized() override
    {
        auto r = getLocalBounds().reduced(8, 6);
        auto bar = r.removeFromTop(36);
        preview.setBounds(bar.removeFromRight(90).reduced(2));
        next.setBounds(bar.removeFromRight(130).reduced(2));
        drop.setBounds(bar.removeFromRight(120).reduced(2));
        strobe.setBounds(bar.removeFromRight(100).reduced(2));
        blackout.setBounds(bar.removeFromRight(120).reduced(2));
        redo.setBounds(bar.removeFromRight(120).reduced(2));
        undo.setBounds(bar.removeFromRight(130).reduced(2));
        info.setBounds(bar);
        auto tabRow = [&](juce::Rectangle<int> row) { const int w = std::min(170, row.getWidth() / numPages); for (auto& t : tabs) t.setBounds(row.removeFromLeft(w).reduced(2)); };
        const int pageHeight = page == 4 || page >= 6 ? 470 : 390;
        auto body = show3d ? r.removeFromBottom(std::min(pageHeight, r.getHeight() - 180)) : r.withTrimmedTop(34);
        if (show3d) { tabRow(r.removeFromBottom(34)); stage.setBounds(r.reduced(0, 4)); }
        else tabRow(r.removeFromTop(34));
        for (auto* p : pages()) p->setBounds(body);
    }

private:
    std::array<lightui::Page*, numPages> pages() { return { &live, &movement, &arrange, &modules, &dmx, &padPage, &manualPage, &lampPage }; }
    void timerCallback() override
    {
        if (! isShowing()) return; // die Engine laeuft weiter, nur gezeichnet wird nicht
        if (++frame % 3 != 0 && ! juce::Process::isForegroundProcess()) return; // im Hintergrund sparsamer
        const auto& e = runner.engine;
        undo.setEnabled(! runner.history.past.empty());
        redo.setEnabled(! runner.history.future.empty());
        lightui::mark(blackout, e.dark(), theme::pink);
        lightui::mark(strobe, e.strobing(), juce::Colour(0xffb8b8bd));
        lightui::mark(drop, e.boostOn, juce::Colour(0xffc78a1e));
        const auto& in = runner.input;
        info.setText(e.source + (e.source == "KI" ? juce::String("  -  ") + light::sceneName(e.ai.scene) + "  -  " + light::patternName(e.current.pattern) : juce::String())
                     + (in.playing ? "   |   " + in.track + "   |   " + juce::String(in.bpm, 1) + " BPM   |   Pegel " + juce::String(juce::roundToInt(juce::jlimit(0.0f, 1.0f, in.energy) * 100)) + " %"
                                   : juce::String("   |   kein Titel laeuft")),
                     juce::dontSendNotification);
        pages()[(size_t) page]->refresh();
        if (show3d) stage.repaint();
    }

    LightRunner& runner;
    Stage stage;
    lightui::LivePage live;
    lightui::MovePage movement;
    lightui::ArrangePage arrange;
    lightui::ModulePage modules;
    lightui::DmxPage dmx;
    lightui::PadPage padPage;
    lightui::ManualPage manualPage;
    lightui::LampPage lampPage;
    juce::TextButton tabs[8], undo { "RUECKGAENGIG" }, redo { "WIEDERHOLEN" }, blackout { "BLACKOUT" }, strobe { "STROBE" }, drop { "DROP BOOST" }, next { "NEXT SCENE" }, preview { "3D an/aus" };
    juce::Label info;
    int page = 0, manualScene = 0, frame = 0;
    bool show3d = true;
};
