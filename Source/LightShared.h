#pragma once
#include "Engine.h"
#include "Midi.h"
#include "Light.h"
#include "Dmx.h"
#include "Library.h"
#include "BinaryData.h"
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <set>

// Verbindung der Licht-Oberflaeche zur MIDI-Zuordnung (wird vom Hauptfenster gefuellt)
struct PadBinding
{
    std::function<void(int)> learn, clear;
    std::function<juce::String(int)> describe;
    std::function<juce::String()> lastSignal;
    std::function<int()> learning; // Aktion, die gerade gelernt wird, oder -1
};

// Laeuft unabhaengig von der sichtbaren Ansicht: liest Decks + Audio, rechnet Licht, sendet DMX.
// Sucht alle 2 Sekunden nach neu angesteckten DMX-Interfaces (im Hintergrund)
class DmxWatcher : private juce::Thread
{
public:
    DmxWatcher() : juce::Thread("dmx-suche") { startThread(juce::Thread::Priority::low); }
    ~DmxWatcher() override { stopThread(3000); }
    std::vector<UsbDmx> takeNew() { const juce::ScopedLock sl(lock); auto r = added; added.clear(); return r; }
private:
    void run() override
    {
        std::set<std::string> known;
        while (! threadShouldExit())
        {
            std::set<std::string> now;
            for (auto d : scanUsbDmx())
            {
                const auto id = std::to_string((int) d.kind) + d.port;
                now.insert(id);
                if (known.count(id)) continue;
                if (d.kind == UsbDmx::Ftdi && probeDmxPro(d.port)) d.kind = UsbDmx::Pro;
                const juce::ScopedLock sl(lock);
                added.push_back(d);
            }
            known = now;
            wait(2000);
        }
    }
    juce::CriticalSection lock;
    std::vector<UsbDmx> added;
};

class LightRunner : private juce::Timer
{
public:
    light::Engine engine;
    light::Input input;
    DmxOutput output;
    PadBinding midi;
    light::History history;
    std::function<void(juce::String, juce::String)> onDevice; // Interface erkannt: Ueberschrift, Text
    std::function<void()> onStateChanged;                     // nach Rueckgaengig / Laden: Anzeige neu fuellen
    std::function<void(bool)> onOpenPage;                     // true = Lampen hinzufuegen, false = manuell

    const std::vector<light::LibraryLamp>& library()
    {
        if (lamps.empty()) lamps = light::readLibrary(BinaryData::fixtures_gz, (size_t) BinaryData::fixtures_gzSize);
        return lamps;
    }
    void undo() { stepHistory(true); }
    void redo() { stepHistory(false); }
    void deviceFound(const UsbDmx& d)
    {
        const auto port = juce::String(d.port);
        const int mode = d.kind == UsbDmx::Pro ? DmxOutput::UsbPro : d.kind == UsbDmx::Udmx ? DmxOutput::UDmx : DmxOutput::OpenDmx;
        const auto what = d.kind == UsbDmx::Pro ? "USB DMX Pro an " + port : d.kind == UsbDmx::Udmx ? juce::String("uDMX-Interface")
                        : d.kind == UsbDmx::Ftdi ? "USB-DMX-Kabel (FTDI) an " + port : "USB-Adapter (CH340) an " + port;
        // Port schon eingestellt (dann ist er belegt und laesst sich nicht pruefen): Einstellung behalten
        if (d.kind != UsbDmx::Udmx && target == port && (dmxMode == DmxOutput::UsbPro || dmxMode == DmxOutput::OpenDmx))
        {
            if (onDevice) onDevice("DMX-Interface erkannt", what + ". Ausgabe ist eingeschaltet.");
            return;
        }
        const bool usbMode = dmxMode == DmxOutput::UsbPro || dmxMode == DmxOutput::OpenDmx;
        juce::String text = what;
        if (d.kind != UsbDmx::Ch340 && (dmxMode == DmxOutput::Off || usbMode))
        {
            configure(mode, port, universe);
            text << ". Ausgabe ist eingeschaltet.";
            if (d.kind == UsbDmx::Udmx) text << " Reagiert nichts: mit Zadig den Treiber WinUSB installieren.";
        }
        else text << ". Ausgabe im LIGHT MODE unter DMX waehlen.";
        if (onDevice) onDevice("DMX-Interface erkannt", text);
    }
    int dmxMode = 0, universe = 0;
    juce::String target;

    LightRunner(Mixer& m, juce::PropertiesFile* p) : mixer(m), props(p)
    {
        if (props != nullptr)
        {
            engine.load(props->getValue("lightData"));
            dmxMode = props->getIntValue("dmxMode", 0);
            universe = props->getIntValue("dmxUniverse", 0);
            target = props->getValue("dmxTarget");
        }
        // Erster Start: Luis' Buehne (2 Spots + 1 Moving Head) statt der alten Demo-Anlage
        if (light::writePatch(engine.fixtures) == light::writePatch(light::parsePatch(light::demoPatch())))
            engine.fixtures = light::parsePatch(light::userPatch(0, 0));
        for (auto& f : engine.fixtures) // Moving Head aus 1.6 hing oben: auf den Boden stellen
            if (f.moving() && f.placed && std::abs(f.x) < 0.01f && std::abs(f.y - 3.6f) < 0.01f && std::abs(f.z + 1.5f) < 0.01f) { f.y = 0.15f; f.z = -1.0f; }
        engine.held.clear();
        history.observe(engine.save());
        output.configure(dmxMode, target, universe);
        startTimerHz(40);
    }
    ~LightRunner() override { stopTimer(); save(); }

    void configure(int mode, const juce::String& newTarget, int newUniverse)
    {
        dmxMode = mode; target = newTarget; universe = newUniverse;
        output.configure(mode, target, universe);
        save();
    }
    // wird zusaetzlich alle paar Sekunden aufgerufen (Wiederherstellung nach Absturz)
    void save()
    {
        if (props == nullptr) return;
        props->setValue("lightData", engine.save());
        props->setValue("dmxMode", dmxMode);
        props->setValue("dmxUniverse", universe);
        props->setValue("dmxTarget", target);
    }
    void refreshNow() { timerCallback(); } // Pad gedrueckt: nicht auf den naechsten Takt des Timers warten
    // KI baut eine komplette Show fuer den laufenden Titel
    bool generateShow()
    {
        if (current < 0) return false;
        const auto s = mixer.decks[(size_t) current].snapshot();
        if (s.track == nullptr || s.beat <= 0) return false;
        const auto& t = *s.track;
        const double barLength = s.beat * 4.0;
        std::vector<juce::Point<float>> bars;
        for (double start = t.firstBeat; start + barLength <= t.audio.getNumSamples(); start += barLength)
        {
            float low = 0, high = 0; int n = 0;
            for (auto i = (size_t) std::max(0.0, start / Track::hop); i < t.peaks.size() && i * Track::hop < start + barLength; ++i, ++n)
            { low += t.peaks[i].low; high += t.peaks[i].high; }
            bars.push_back({ n > 0 ? low / n : 0.0f, n > 0 ? high / n : 0.0f });
        }
        if (bars.empty()) return false;
        engine.arrangements[t.name] = light::generateShow(bars);
        save();
        return true;
    }

private:
    float loudness(int d) // wie laut ist dieses Deck gerade im Mix?
    {
        const float x = mixer.crossfader.load();
        auto& deck = mixer.decks[(size_t) d];
        const juce::ScopedLock sl(deck.lock);
        if (! deck.playing || deck.track == nullptr) return 0.0f;
        const float xf = std::min(1.0f, (d % 2 == 0 ? 1.0f - x : x) * 2.0f);
        return deck.level * deck.volume * deck.volume * xf;
    }
    // Das Deck, das man am lautesten hoert, gibt den Takt vor
    void pickDeck()
    {
        float best = 0.001f, second = 0.0f; int found = -1;
        for (int d = 0; d < 4; ++d)
        {
            float score = loudness(d);
            if (d == current) score *= 1.25f; // nicht staendig hin und her springen
            if (score > best) { second = best; best = score; found = d; }
            else second = std::max(second, score);
        }
        current = found;
        input.transition = found >= 0 && second > best * 0.35f && second > 0.01f;
    }
    void readEffects()
    {
        int bits = 0;
        auto add = [&bits](const MergeFx& fx)
        {
            if (! fx.active) return;
            if (fx.type == MergeFx::Echo || fx.type == MergeFx::Reverb || fx.type == MergeFx::Delay || fx.type == MergeFx::PingPong) bits |= 1;
            if (fx.type == MergeFx::Roll || fx.type == MergeFx::Trans) bits |= 2;
            if (fx.type == MergeFx::Noise) bits |= 4;
        };
        { const juce::ScopedLock sl(mixer.beatLock); for (auto& u : mixer.units) add(u.fx); }
        if (current >= 0) { auto& deck = mixer.decks[(size_t) current]; const juce::ScopedLock sl(deck.lock); add(deck.fx); add(deck.padFx); }
        input.audioFx = bits;
    }
    void analyse()
    {
        const int end = mixer.vizWrite.load();
        const float lowK = (float) (1.0 - std::exp(-6.2832 * 150.0 / mixer.rate));
        const float midK = (float) (1.0 - std::exp(-6.2832 * 2500.0 / mixer.rate));
        float l = 0, m = 0, h = 0, all = 0;
        for (int i = 0; i < 1024; ++i)
        {
            const float x = mixer.vizRing[(size_t) ((end + 1024 + i) % 2048)].load();
            lowState += lowK * (x - lowState);
            wideState += midK * (x - wideState);
            all += x * x;
            l += lowState * lowState; m += (wideState - lowState) * (wideState - lowState); h += (x - wideState) * (x - wideState);
        }
        l = std::sqrt(l / 1024); m = std::sqrt(m / 1024); h = std::sqrt(h / 1024);
        peak = std::max({ 0.05f, l, m, h, peak * 0.9995f }); // Klangfarbe passt sich an
        input.low = l / peak; input.mid = m / peak; input.high = h / peak;
        // Lautstaerke im Vergleich zu den lautesten Stellen der letzten Minuten
        envelope += (std::sqrt(all / 1024) - envelope) * 0.08f;
        reference = std::max({ 0.12f, envelope, reference * 0.9998f });
        input.energy = envelope / reference;
    }
    void timerCallback() override
    {
        pickDeck();
        input.playing = current >= 0;
        input.seconds = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        if (current >= 0)
        {
            const auto s = mixer.decks[(size_t) current].snapshot();
            input.track = s.track->name;
            input.bpm = s.bpm > 0 ? s.bpm : 120.0;
            input.beat = s.beat > 0 ? (s.pos - s.track->firstBeat) / s.beat : s.pos / s.track->sampleRate * 2.0;
        }
        analyse();
        readEffects();
        engine.render(input);
        int used = 1;
        for (auto& f : engine.fixtures) used = std::max(used, f.universe);
        output.set(engine.dmx, used);
        // Stand fuer "Rueckgaengig" merken, aber nicht mitten in einer Mausbewegung
        if (++ticks % 16 == 0 && ! juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown()) history.observe(engine.save());
        if (ticks % 200 == 0) save();
        for (auto& d : watcher.takeNew()) deviceFound(d);
    }

    void stepHistory(bool back)
    {
        history.observe(engine.save());
        if (! (back ? history.back() : history.forward())) return;
        engine.load(history.present);
        history.present = engine.save();
        save();
        if (onStateChanged) onStateChanged();
    }

    DmxWatcher watcher;
    std::vector<light::LibraryLamp> lamps;
    Mixer& mixer;
    juce::PropertiesFile* props;
    int current = -1, ticks = 0;
    float lowState = 0, wideState = 0, peak = 0.05f, envelope = 0, reference = 0.12f;
};
