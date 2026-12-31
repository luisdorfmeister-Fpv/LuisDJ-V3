#include <set>
#include "../Source/Midi.h"
#include "../Source/Light.h"
#include "../Source/Dmx.h"
#include "../Source/Library.h"
#include "BinaryData.h"
#include <iostream>

static int failed = 0;
#define CHECK(x) do { if (! (x)) { std::cout << "FEHLER Zeile " << __LINE__ << ": " #x "\n"; ++failed; } } while (false)

static Track::Ptr clicks(double bpm)
{
    Track::Ptr t = new Track();
    t->audio.setSize(2, 44100 * 30);
    t->audio.clear();
    for (double p = 0; p < t->audio.getNumSamples() - 2000; p += 44100 * 60 / bpm)
        for (int i = 0; i < 2000; ++i)
            for (int c = 0; c < 2; ++c)
                t->audio.setSample(c, (int) p + i, (float) (std::sin(i * 0.02) * (1.0 - i / 2000.0)));
    t->analyse();
    return t;
}

int main()
{
    Mixer mixer; mixer.prepare(44100, 512);
    MidiMapper midi(mixer);
    auto send = [&](int s, int a, int b) { midi.handle(juce::MidiMessage(s, a, b)); };
    auto a = clicks(128), b = clicks(124);
    std::cout << "BPM " << a->bpm << " / " << b->bpm << "\n";
    CHECK(std::abs(a->bpm - 128) < 0.5);
    CHECK(std::abs(b->bpm - 124) < 0.5);
    mixer.decks[0].load(a); mixer.decks[1].load(b);

    juce::AudioBuffer<float> out(4, 512);
    auto run = [&](int blocks) { float peak = 0; for (int i = 0; i < blocks; ++i) { mixer.process(out.getArrayOfWritePointers(), 4, 512); peak = std::max(peak, out.getMagnitude(0, 0, 512)); } return peak; };

    send(0x90, 0x0B, 127);
    CHECK(mixer.decks[0].playing);
    CHECK(run(100) > 0.1f);
    send(0x91, 0x0B, 127); send(0x91, 0x58, 127);
    CHECK(std::abs(mixer.decks[1].currentBpm() - mixer.decks[0].currentBpm()) < 0.1);

    send(0xB0, 0x13, 0); send(0xB0, 0x33, 0);
    CHECK(mixer.decks[0].volume == 0.0f);
    send(0x97, 0x00, 127);
    CHECK(mixer.decks[0].hotcues[0] >= 0);
    send(0x98, 0x00, 127);
    CHECK(mixer.decks[0].hotcues[0] < 0);
    send(0x97, 0x64, 127);
    CHECK(mixer.decks[0].loopBeats == 4.0);
    send(0xB6, 0x1F, 127);
    CHECK(mixer.crossfader > 0.99f);
    send(0xB6, 0x17, 0);
    CHECK(mixer.decks[0].filter == 0.0f);

    send(0x90, 0x36, 127);
    const double before = mixer.decks[0].pos;
    send(0xB0, 0x22, 40);
    run(50);
    CHECK(mixer.decks[0].pos < before);
    send(0x90, 0x36, 0);
    CHECK(! mixer.decks[0].scratching);

    // Tonart: A-Moll-Kadenz (Am - Dm - E - Am)
    Track::Ptr k = new Track();
    k->audio.setSize(2, 44100 * 16); k->audio.clear();
    const int chords[4][3] { { 57, 60, 64 }, { 62, 65, 69 }, { 64, 68, 71 }, { 57, 60, 64 } };
    for (int i = 0; i < k->audio.getNumSamples(); ++i)
    {
        float v = 0;
        for (int note : chords[(i / (44100 * 2)) % 4])
            v += 0.2f * (float) std::sin(6.283185307 * 440.0 * std::pow(2.0, (note - 69) / 12.0) * i / 44100.0);
        k->audio.setSample(0, i, v); k->audio.setSample(1, i, v);
    }
    k->analyseKey();
    std::cout << "Tonart " << k->key << "\n";
    CHECK(k->key == "Am  8A");

    // Auto Sync: zweites Deck folgt dem Tempo des Masters
    Mixer m2; m2.prepare(44100, 512); MidiMapper midi2(m2);
    m2.decks[0].load(a); m2.decks[1].load(b); m2.autoSync = true;
    m2.togglePlay(0); m2.togglePlay(1);
    m2.decks[0].tempo = 0.5; m2.updateSync();
    CHECK(std::abs(m2.decks[1].currentBpm() - m2.decks[0].currentBpm()) < 0.01);

    // Merge FX ueber die FLX6-Tasten
    auto send2 = [&](int s, int x, int y) { midi2.handle(juce::MidiMessage(s, x, y)); };
    auto run2 = [&](int blocks) { float peak = 0; for (int i = 0; i < blocks; ++i) { m2.process(out.getArrayOfWritePointers(), 4, 512); peak = std::max(peak, out.getMagnitude(0, 0, 512)); CHECK(std::isfinite(peak)); } return peak; };
    for (int type = 0; type < MergeFx::numMergeTypes; ++type)
    {
        CHECK(m2.decks[0].fx.type == type);
        send2(0x94, 0x2E, 127); CHECK(m2.decks[0].fx.active);
        send2(0xB4, 0x08, 1);   CHECK(std::abs(m2.decks[0].fx.amount - 0.305f) < 0.001f);
        for (int i = 0; i < 20; ++i) send2(0xB4, 0x08, 10);
        CHECK(m2.decks[0].fx.amount > 0.55f && m2.decks[0].fx.amount < 0.65f);
        CHECK(run2(200) > 0.05f);
        for (int i = 0; i < 10; ++i) send2(0xB4, 0x08, 127 - 4);
        CHECK(m2.decks[0].fx.amount < 0.55f);
        m2.fxEndStops = false;
        send2(0x94, 0x2E, 127); CHECK(! m2.decks[0].fx.active && m2.decks[0].playing);
        send2(0x94, 0x2F, 127);
    }
    m2.fxEndStops = true;
    m2.decks[1].playing = false;
    send2(0x94, 0x2E, 127); run2(100);
    send2(0x94, 0x2E, 127); CHECK(! m2.decks[0].playing);
    CHECK(run2(20) > 0.01f);    // Ausklang hoerbar
    run2(600); CHECK(run2(20) < 0.001f);

    // Deck-Taste, Browse und Laden
    send2(0x92, 0x3C, 127); CHECK(midi2.sideDeck[0] == 2);
    int moved = 0, loaded = -1;
    midi2.onBrowse = [&](int s) { moved += s; }; midi2.onLoad = [&](int d) { loaded = d; };
    send2(0xB6, 0x40, 1); send2(0xB6, 0x40, 1); send2(0xB6, 0x40, 127); CHECK(moved == 1);
    send2(0x96, 0x47, 127); CHECK(loaded == 1);

    // Sampler-Pad
    Track::Ptr s = new Track(); s->audio.setSize(2, 4000);
    for (int i = 0; i < 4000; ++i) { s->audio.setSample(0, i, 0.5f); s->audio.setSample(1, i, 0.5f); }
    m2.setSample(4, s);
    send2(0x99, 0x30, 127); CHECK(m2.samples[4].playing); CHECK(run2(1) > 0.2f);

    // Pads, Loops und Beat FX ueber die FLX6-Tasten
    Mixer m3; m3.prepare(44100, 512); MidiMapper midi3(m3);
    auto send3 = [&](int st, int x, int y) { midi3.handle(juce::MidiMessage(st, x, y)); };
    auto run3 = [&](int blocks) { float peak = 0; for (int i = 0; i < blocks; ++i) { m3.process(out.getArrayOfWritePointers(), 4, 512); peak = std::max(peak, out.getMagnitude(0, 0, 512)); CHECK(std::isfinite(peak)); } return peak; };
    m3.decks[0].load(a); m3.togglePlay(0); run3(50);
    auto& d0 = m3.decks[0];
    const double beat = d0.beatLength();

    double p0 = d0.pos; send3(0x97, 0x25, 127); CHECK(std::abs(d0.pos - p0 - 4 * beat) < 2);
    send3(0x97, 0x24, 127); CHECK(std::abs(d0.pos - p0) < 2);

    send3(0x97, 0x62, 127); CHECK(d0.loopBeats == 1.0);
    send3(0x90, 0x53, 127); CHECK(d0.loopBeats == 2.0);
    send3(0x90, 0x4D, 127); CHECK(d0.loopEnd < 0);
    send3(0x90, 0x4D, 127); CHECK(d0.loopBeats == 2.0);
    send3(0x90, 0x4D, 127);

    midi3.holdMs = 0;
    send3(0x90, 0x10, 127); juce::Thread::sleep(2); send3(0x90, 0x10, 0); CHECK(d0.loopBeats == 4.0);
    send3(0x90, 0x4D, 127);

    for (int pad = 0; pad < 8; ++pad)
    {
        send3(0x97, 0x10 + pad, 127); CHECK(d0.padFxHeld == pad); run3(30);
        send3(0x97, 0x10 + pad, 0);   CHECK(d0.padFxHeld == -1 && ! d0.padFx.active && ! d0.braking);
        run3(10);
    }

    send3(0x94, 0x1C, 127); CHECK(m3.units[0].target == 0);
    for (int t = 0; t < MergeFx::numTypes; ++t)
    {
        send3(0x94, 0x47, 127); CHECK(m3.units[0].fx.active);
        send3(0xB4, 0x02, 100); send3(0x94, 0x07, 127); send3(0x94, 0x06, 127);
        CHECK(run3(60) > 0.02f);
        send3(0x94, 0x47, 127); CHECK(! m3.units[0].fx.active);
        send3(0x94, 0x63, 127);
    }
    send3(0x94, 0x14, 127); CHECK(m3.units[0].target == 4);
    send3(0x94, 0x47, 127); CHECK(run3(50) > 0.02f);

    // FX2, Beat-Werte, Tap und Release
    send3(0x94, 0x47, 127); run3(1000);
    send3(0x95, 0x1C, 127); send3(0x95, 0x47, 127); CHECK(m3.units[1].fx.active && ! m3.units[0].fx.active);
    CHECK(run3(30) > 0.02f);
    for (int i = 0; i < 10; ++i) send3(0x95, 0x07, 127);
    CHECK(Mixer::fractionName(m3.units[1].index) == "32"); run3(30);
    send3(0x95, 0x47, 127);
    m3.tapTempo(1000); m3.tapTempo(1500); CHECK(std::abs(m3.tapBpm - 120.0) < 0.1);
    m3.tapAuto(); CHECK(m3.tapBpm == 0.0);
    send3(0x94, 0x1C, 127); send3(0x94, 0x43, 127); CHECK(d0.braking);
    run3(150); const double stopped = d0.pos; run3(10); CHECK(std::abs(d0.pos - stopped) < 1);
    send3(0x94, 0x43, 0); CHECK(! d0.braking); run3(10); CHECK(d0.pos > stopped);

    // Licht: Engine, Arrangement, DMX-Pakete
    {
        light::Engine e;
        CHECK(e.fixtures.size() == 8);
        CHECK(e.library.size() == 170);
        light::Input in; in.playing = true; in.track = "T"; in.low = 0.8f;
        auto sum = [&] { int n = 0; for (auto v : e.dmx[0]) n += v; return n; };
        in.beat = 0.0; e.render(in); CHECK(e.source == "MANUELL" && e.dmx[0][2] == 0);  // Start: dunkel
        e.aiOn = true; in.beat = 0.1; e.render(in); CHECK(e.source == "KI" && sum() > 0);
        const auto pan = e.dmx[0][0];
        in.beat = 2.0; e.render(in); CHECK(e.dmx[0][0] != pan);                        // Kopf bewegt sich
        e.blackout = true; e.render(in);
        CHECK(e.dmx[0][2] == 0 && e.dmx[0][32] == 0); e.blackout = false;
        in.energy = 0.0f; e.render(in); CHECK(e.dmx[0][2] == 0);                       // Stille = kein Licht
        // leise deutlich dunkler als laut
        auto bright = [&](float energy) { in.energy = energy; int n = 0; for (int i = 0; i < 16; ++i) { in.beat = 2.0 + i * 0.25; e.render(in); n += sum(); } return n; };
        const int quiet = bright(0.25f), loud = bright(1.0f);
        CHECK(quiet < loud);
        e.arrangements["T"] = { { 0, 16, light::SceneLane, light::Dark, 0 } };
        in.beat = 2; e.render(in); CHECK(e.source == "ARRANGEMENT" && e.dmx[0][2] == 0);
        e.arrangements["T"].push_back({ 0, 16, light::EffectLane, light::Solid, 0 });
        e.render(in); CHECK(e.dmx[0][2] > 0);                                          // Effektspur ueberschreibt
        in.beat = 20; e.render(in); CHECK(e.source == "KI");
        // Jedes Muster, jede Farbe, jede Bewegung bleibt in den Grenzen
        for (int p = 0; p < light::numPatterns; ++p)
            for (int k = 0; k < 64; ++k)
            {
                const float v = light::Engine::patternLevel(p, k % 8, 8, k * 0.37, 0.5f);
                CHECK(v >= 0.0f && v <= 1.0f);
            }
        e.panMin = 0.3f; e.panMax = 0.7f;
        for (int m = 0; m < light::numMoves; ++m)
            for (int k = 0; k < 40; ++k)
            {
                const auto q = e.movePosition(m, k * 0.41, k % 4, 4, 8.0f, 1.0f);
                CHECK(q.x >= 0.3f && q.x <= 0.7f && q.y >= 0.0f && q.y <= 1.0f);
            }
        e.panMin = 0; e.panMax = 1;
        e.paths.push_back({ "Linie", { { 0, 0.5f }, { 1, 0.5f } } });
        CHECK(std::abs(e.movePosition(light::numMoves, 4.0, 0, 1, 8.0f, 1.0f).x - 0.5f) < 0.01f);
        // KI: Bass weg -> Break, Bass zurueck -> Drop, Effekte wechseln
        in.energy = 1.0f;
        auto bars = [&](int from, int count, float low) { for (int i = from * 4; i < (from + count) * 4; ++i) { in.beat = i; in.low = low; e.render(in); } };
        e.ai = {};
        bars(0, 8, 0.8f); CHECK(e.ai.scene == light::Groove);
        bars(8, 4, 0.05f); CHECK(e.ai.scene == light::Break || e.ai.scene == light::Build);
        bars(12, 2, 0.8f); CHECK(e.ai.scene == light::Drop);
        std::set<int> used(e.ai.history.begin(), e.ai.history.end());
        CHECK(used.size() == e.ai.history.size() && used.size() >= 4);                  // keine Wiederholung
        const auto show = light::generateShow({ { .8f, .3f }, { .8f, .3f }, { .05f, .1f }, { .05f, .1f }, { .8f, .3f } });
        CHECK(show.size() == 4 && show.back().value == light::Drop && show.back().start == 16);
        // Kanalbelegung mit 16 Bit, Festwert, zweitem Universe
        light::Fixture f;
        CHECK(light::parseFixture("2.15 P,p,T,t,=255,D,R,G,B,W,0 @1,4,0", f) && f.universe == 2 && f.channels.size() == 11 && f.placed);
        CHECK(! light::parseFixture("510 RGBW", f));
        CHECK(! light::parseFixture("1 XYZ", f));
        for (int a = 0; a < light::numSpotProfiles; ++a)
            for (int b = 0; b < light::numHeadProfiles; ++b)
            {
                const auto rig = light::parsePatch(light::userPatch(a, b));
                CHECK(rig.size() == 3 && rig[0].channels.size() == 7 && rig[1].address == 8 && rig[2].channels.size() == 11 && rig[2].moving());
            }
        light::Engine two; two.fixtures = light::parsePatch("2.15 =200,D,R,G,B");
        two.manual = light::sceneLook(light::Groove); two.manual.pattern = light::Solid; two.manual.level = 1;
        two.render({}); CHECK(two.dmx[1][14] == 200 && two.dmx[1][15] > 0 && two.dmx[0][14] == 0);
        CHECK(two.decode(two.fixtures[0]).dimmer > 0.1f);
        // Speichern und Laden
        e.presets.push_back({ "A", light::sceneLook(light::Drop) });
        e.library.push_back({ "Meins", "TEST", 1, 2, 3, 4, true, true });
        e.library[0].enabled = false;
        light::Engine back;
        CHECK(back.load(e.save()));
        CHECK(back.arrangements["T"].size() == 2 && back.paths.size() == 1 && back.presets.size() == 1);
        CHECK(back.library.size() == 171 && ! back.library[0].enabled);
        CHECK(! back.load("kaputt"));
        CHECK(back.importModules(e.exportModules()) == 1);
        const auto art = DmxOutput::artNetPacket(e.dmx[0], 1, 1);
        CHECK(art.size() == 530 && art[0] == 'A' && art[9] == 0x50 && art[14] == 1);
        const auto acn = DmxOutput::sacnPacket(e.dmx[0], 1, 1);
        CHECK(acn.size() == 638 && acn[4] == 'A' && acn[114] == 1 && acn[108] == 100 && acn[123] == 2 && acn[124] == 1);
        const auto usb = DmxOutput::usbProPacket(e.dmx[0]);
        CHECK(usb.size() == 518 && usb[0] == 0x7E && usb[2] == 1 && usb[3] == 2 && usb.back() == 0xE7);
        // Luis' PAR: keine weisse LED, Weiss = Rot + Gruen + Blau; CH5-7 bleiben 0
        {
            light::Engine s; s.fixtures = light::parsePatch(light::userPatch(0, 0));
            s.manual = light::sceneLook(light::Groove); s.manual.pattern = light::Solid; s.manual.palette = light::numPalettes - 1;
            s.render({});
            CHECK(s.dmx[0][0] > 0 && s.dmx[0][1] == 255 && s.dmx[0][2] > 200 && s.dmx[0][3] > 150 && s.dmx[0][4] == 0 && s.dmx[0][5] == 0 && s.dmx[0][6] == 0);
        }
        // Bibliothek: jede Belegung muss lesbar sein
        {
            const auto lib = light::readLibrary(BinaryData::fixtures_gz, (size_t) BinaryData::fixtures_gzSize);
            CHECK(lib.size() > 1500);
            int bad = 0, modes = 0;
            for (auto& l : lib) for (auto& m : l.modes) { ++modes; if (light::parseMap(m.map).empty()) ++bad; }
            CHECK(modes > 4000 && bad == 0);
            const auto hits = light::searchLibrary(lib, "stairville beam b5r");
            CHECK(! hits.empty());
            light::Engine l; l.fixtures.clear();
            for (auto& m : lib[(size_t) hits[0]].modes)
            {
                light::Fixture f;
                CHECK(light::parseFixture("1 " + m.map + " @0,3,0 #Mein Head 1", f) && f.moving() && f.has('C') && f.name == "Mein Head 1");
                l.fixtures = { f };
                const auto again = light::parsePatch(light::writePatch(l.fixtures));
                CHECK(again.size() == 1 && again[0].channels.size() == f.channels.size() && again[0].name == f.name);
            }
            // jede Lampe laesst sich rechnen
            for (int i = 0; i < (int) lib.size(); i += 37)
            {
                l.fixtures = light::parsePatch("1 " + lib[(size_t) i].modes.front().map); l.poses.clear(); l.wheelHold.clear();
                l.aiOn = true; light::Input run; run.playing = true; run.beat = 5; l.render(run);
            }
        }
        // Buehne, freie Adressen, Manuell, Rueckgaengig
        {
            light::Engine m; m.fixtures = light::parsePatch(light::userPatch(0, 0));
            CHECK(m.fixtures.size() == 3 && m.fixtures[2].name == "Moving Head" && m.fixtures[2].placed);
            CHECK(light::nextFreeAddress(m.fixtures, 1, 7) == 26 && light::nextFreeAddress(m.fixtures, 2, 7) == 1);
            m.aiOn = true; light::Input run; run.playing = true; run.beat = 1; run.low = 0.8f;
            m.holdColour(0, juce::Colours::blue); m.holdPosition(2, 0.25f, 0.75f); m.holdGobo(2, 2); m.render(run);
            CHECK(m.dmx[0][0] == 255 && m.dmx[0][1] == 0 && m.dmx[0][3] == 255 && m.dmx[0][14] == 64 && m.dmx[0][14 + 8] == 30);
            m.toggleBlackout(); m.render(run); CHECK(m.dmx[0][0] == 0 && m.dmx[0][3] == 0 && m.dmx[0][14] == 64); m.toggleBlackout();
            {
                light::Engine n; n.fixtures = light::parsePatch("1 RGB"); n.holdColour(0, juce::Colours::red); n.holdDimmer(0, 0.5f);
                CHECK(n.held[1001] == 128 && n.held[1002] == 0);
                light::Engine q; q.fixtures = light::parsePatch(light::userPatch(0, 0)); q.aiOn = true;
                const auto saved = q.save(); light::Input go; go.playing = true; go.track = "A"; go.low = 0.9f; go.high = 0.5f;
                for (int k = 0; k < 2000; ++k) { go.beat = k * 0.1; q.render(go); }
                CHECK(q.save() == saved); // KI darf "Rueckgaengig" nicht vollschreiben
            }
            m.release(0); CHECK(! m.isHeld(0, "DRGB") && m.isHeld(2, "PT"));
            light::History h; h.observe(m.save());
            m.removeFixture(2); h.observe(m.save()); CHECK(m.fixtures.size() == 2 && m.held.empty());
            CHECK(h.back() && m.load(h.present) && m.fixtures.size() == 3);
            CHECK(h.forward() && m.load(h.present) && m.fixtures.size() == 2);
            CHECK(! h.forward());
        }
        // Festival: Drop beginnt mit weissem Blinder, Aufbau hebt die Koepfe
        {
            light::Engine f; f.fixtures = light::parsePatch(light::userPatch(0, 0)); f.aiOn = true;
            light::Input run; run.playing = true; run.track = "F"; run.beat = 0.2;
            f.ai.scene = light::Drop; f.ai.bar = 0; f.ai.barsInScene = 0; f.ai.dropStart = -100;
            f.render(run); CHECK(f.dmx[0][0] > 200 && f.dmx[0][1] == 255 && f.dmx[0][2] == 255 && f.dmx[0][3] == 255);
            f.ai.scene = light::Build; f.render(run); const auto low = f.dmx[0][14 + 2];
            f.ai.barsInScene = 3; run.beat = 3.2; f.render(run); CHECK(f.dmx[0][14 + 2] < low);
        }
        // Abwechslung im Drop, Head am Boden, Ziehen macht den Strahl sichtbar
        {
            light::Engine v; v.fixtures = light::parsePatch(light::userPatch(0, 0)); v.aiOn = true;
            CHECK(v.fixtures[2].y < 0.5f);
            light::Input run; run.playing = true; run.track = "V"; run.low = 0.9f; run.high = 0.5f;
            v.ai.scene = light::Drop; v.ai.bar = 0;
            std::set<juce::uint32> seen;
            for (int k = 1; k < 64 * 8; ++k)
            {
                run.beat = k / 8.0; v.ai.scene = light::Drop; v.render(run);
                if (v.dmx[0][0] > 60) seen.insert((juce::uint32) ((v.dmx[0][1] > 100) | (v.dmx[0][2] > 100) << 1 | (v.dmx[0][3] > 100) << 2));
            }
            CHECK(seen.size() >= 6);
            light::Engine w; w.fixtures = light::parsePatch(light::userPatch(0, 0));
            w.holdPosition(2, 0.2f, 0.5f); w.render(light::Input {});
            CHECK(w.decode(w.fixtures[2]).dimmer > 0.9f && w.decode(w.fixtures[2]).pan < 0.25f);
            w.holdPosition(0, 0.5f, 0.5f); CHECK(! w.isHeld(0, "D"));
        }
        // Pad-Funktionen
        {
            light::Engine p; p.fixtures = light::parsePatch(light::userPatch(0, 0)); // Luis' Head
            p.aiOn = true;
            light::Input run; run.playing = true; run.track = "T"; run.low = 0.8f;
            auto step = [&](double beat) { run.beat = beat; p.render(run); };
            auto lit = [&] { int n = 0; for (int i = 0; i < 7; ++i) n += p.dmx[0][(size_t) i]; return n + p.dmx[0][14 + 5]; };
            CHECK(! p.strobeOn);
            step(0.0); CHECK(p.source == "KI" && lit() > 0);
            p.toggleStrobe(); step(8.0); CHECK(p.dmx[0][0] == 255 && p.dmx[0][19] == 255);
            step(8.2); CHECK(p.dmx[0][0] == 0);                                // 4 Blitze pro Beat
            p.toggleBlackout(); step(8.25);
            CHECK(p.source == "BLACKOUT" && lit() == 0 && ! p.strobeOn);
            p.triggerDrop(); p.toggleStrobe(); CHECK(! p.boostOn && ! p.strobeOn); // Blackout hat Vorrang
            p.testChannel = 100; p.testValue = 200; step(8.3); CHECK(p.dmx[0][99] == 0); p.testChannel = 0;
            p.toggleBlackout(); step(9.0); CHECK(p.source == "KI" && lit() > 0);
            p.triggerDrop(); step(9.5); CHECK(p.source == "DROP BOOST");
            for (int i = 0; i < 100; ++i) step(9.5 + i * 0.5);
            CHECK(p.boostOn && p.source == "DROP BOOST");                        // laeuft, bis man nochmal drueckt
            p.triggerDrop(); step(60.0); CHECK(! p.boostOn && p.source == "KI");
            p.pads.dropBeats = 8; p.triggerDrop(); for (int i = 0; i < 20; ++i) step(60.0 + i * 0.5);
            CHECK(! p.boostOn);                                                  // feste Laenge endet selbst
            p.holdStrobe(true); step(72.0); CHECK(p.dmx[0][0] == 255);
            p.holdBlackout(true); step(72.0); CHECK(p.source == "BLACKOUT" && lit() == 0);
            p.holdBlackout(false); step(72.0); CHECK(p.strobing() && p.dmx[0][0] == 255);
            p.holdStrobe(false); CHECK(! p.strobing());
            // Gobo: Kanal 6 im Head (Adresse 15)
            step(72.5); CHECK(p.dmx[0][14 + 6] == 255 && p.dmx[0][14 + 7] == 0 && p.dmx[0][14 + 9] == 0 && p.dmx[0][14 + 10] == 0); // Shutter offen, Rest 0
            p.gobo = 3; step(73.0); CHECK(p.dmx[0][14 + 8] == 45);
            p.setGobos("0,200"); step(73.5); CHECK(p.dmx[0][14 + 8] == 200);
            p.holdBlackout(true); step(74.0); CHECK(p.dmx[0][14 + 8] == 0); p.holdBlackout(false);
            CHECK(p.wheelValue(juce::Colours::red) == 15 && p.wheelValue(juce::Colours::white) == 5);
            p.pads.strobeLevel = 0.5f; p.pads.dropBeats = 32; p.setWheel("rot=20");
            light::Engine back; CHECK(back.load(p.save()));
            CHECK(back.pads.dropBeats == 32 && back.pads.strobeLevel == 0.5f && back.wheelValue(juce::Colours::red) == 20 && ! back.strobeOn && ! back.blackout && back.goboText == "0,200");
        }
        // MIDI: nur das zugewiesene Pad wird zur Licht-Taste, die anderen bleiben Hot Cues
        {
            Mixer m2; MidiMapper map { m2 };
            int fired = 0, downs = 0, ups = 0; map.onLight = [&](int a2, bool down) { fired = a2; (down ? downs : ups)++; };
            CHECK(MidiMapper::isHotCuePad(0x97, 0) && ! MidiMapper::isHotCuePad(0x90, 0x0B));
            map.learned[MidiMapper::keyOf(0x90, 0x0B)] = { MidiMapper::Play, 0 };
            map.assign(MidiMapper::keyOf(0x97, 0), MidiMapper::LightBlackout);
            map.assign(MidiMapper::keyOf(0x97, 3), MidiMapper::LightBlackout);
            CHECK(map.learned.size() == 2 && map.keyFor(MidiMapper::LightBlackout) == MidiMapper::keyOf(0x97, 3));
            map.handle(juce::MidiMessage(0x97, 3, 127)); CHECK(fired == MidiMapper::LightBlackout);
            map.handle(juce::MidiMessage(0x97, 3, 0)); CHECK(downs == 1 && ups == 1); // halten: an, loslassen: aus
            map.handle(juce::MidiMessage(0x97, 3, 127)); map.handle(juce::MidiMessage(0x87, 3, 64)); CHECK(ups == 2);
            map.handle(juce::MidiMessage(0x97, 3, 127)); map.handle(juce::MidiMessage(0x98, 3, 0)); CHECK(ups == 3); // Shift dazwischen
            map.assign(MidiMapper::keyOf(0x97, 5), MidiMapper::LightDrop); downs = ups = 0;
            map.handle(juce::MidiMessage(0x97, 5, 127)); map.handle(juce::MidiMessage(0x97, 5, 0)); CHECK(downs == 1 && ups == 0); // Drop: nur Druck zaehlt
            fired = 0;
            map.handle(juce::MidiMessage(0x97, 1, 127)); CHECK(fired == 0);
        }
        int got = 0; midi.onLight = [&](int a2, bool) { got = a2; };
        midi.apply(MidiMapper::LightBlackout, 0, 1.0f, true); CHECK(got == MidiMapper::LightBlackout);
    }

    std::cout << (failed == 0 ? "Alle Tests bestanden\n" : "Tests fehlgeschlagen\n");
    return failed == 0 ? 0 : 1;
}
