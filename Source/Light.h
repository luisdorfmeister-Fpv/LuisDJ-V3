#pragma once
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <deque>
#include <map>
#include <set>

// Licht-Engine ohne Oberflaeche: aus Takt und Klang werden DMX-Universen.
// NEUE EFFEKTE: Namen in patternName() ergaenzen, Formel in patternLevel(), Szene in scenePool().
namespace light
{
enum Pattern { Solid, BassPulse, BeatFlash, Chase, DoubleChase, PingPong, Wipe, CenterOut, OutCenter, OddEven,
               DimmerWave, Sparkle, BuildUp, Explosion, Strobe, Breathe, Stack, numPatterns };
enum ColourMode { TwoTone, BeatSwap, Morph, ColourChase, Gradient, Rainbow, Split, EnergyColour, WhiteAccent, BarColour, numColourModes };
enum Move { Still, Circle, Eight, Sine, Triangle, Fan, Sweep, Mirror, Wave, Cross, Random, numMoves };
enum Scene { Intro, Groove, Build, Drop, Break, Dark, numScenes };
enum Lane { SceneLane, EffectLane, ColourLane, MoveLane, numLanes };

inline const char* patternName(int i)
{
    const char* n[] { "Farbe", "Bass-Puls", "Beat-Flash", "Lauflicht", "Doppel-Lauf", "Ping-Pong", "Wipe", "Mitte raus", "Nach innen",
                      "Gerade/Ungerade", "Dimmer-Welle", "Funkeln", "Build-up", "Drop-Explosion", "Strobe", "Atmen", "Stapeln" };
    return n[i];
}
inline const char* colourModeName(int i)
{
    const char* n[] { "Zweifarbig", "Beat-Wechsel", "Morph", "Color Chase", "Verlauf", "Rainbow", "Links/Rechts", "Energie", "Weiss-Akzent", "Takt-Farbe" };
    return n[i];
}
inline const char* moveName(int i) { const char* n[] { "STILL", "KREIS", "ACHT", "SINUS", "DREIECK", "FAECHER", "SWEEP", "SPIEGEL", "WELLE", "CROSS", "ZUFALL" }; return n[i]; }
inline const char* sceneName(int i) { const char* n[] { "INTRO", "GROOVE", "BUILD", "DROP", "BREAK", "AUS" }; return n[i]; }
inline const char* laneName(int i) { const char* n[] { "SZENE", "EFFEKT", "FARBE", "BEWEGUNG" }; return n[i]; }
constexpr int numPalettes = 8;
inline const char* paletteName(int i) { const char* n[] { "OCEAN", "FIRE", "NEON", "FOREST", "SUNSET", "ICE", "UV", "WEISS" }; return n[i]; }
inline juce::Colour paletteColour(int p, int i)
{
    const juce::uint32 c[numPalettes][2] { { 0xff0050ff, 0xff00e0c0 }, { 0xffff1a00, 0xffff9000 }, { 0xffff00a0, 0xff00d0ff },
        { 0xff00c030, 0xffb0ff00 }, { 0xffff3060, 0xff8020ff }, { 0xff60c0ff, 0xffd0f0ff }, { 0xff5000ff, 0xffc000ff }, { 0xffffffff, 0xffffe0b0 } };
    return juce::Colour(c[juce::jlimit(0, numPalettes - 1, p)][i & 1]);
}

struct Look
{
    int pattern = Solid, colour = TwoTone, palette = 0, move = Circle;
    float speed = 8.0f;              // Beats pro Bewegungsrunde
    float size = 0.5f, level = 1.0f;
};
inline Look sceneLook(int scene)
{
    switch (scene)
    {
        case Intro:  return { Breathe,   Morph,       0, Sweep,  16.0f, 0.35f, 0.6f };
        case Groove: return { Chase,     TwoTone,     2, Circle,  8.0f, 0.5f,  0.85f };
        case Build:  return { BuildUp,   TwoTone,     4, Wave,    4.0f, 0.65f, 1.0f };
        case Drop:   return { BassPulse, WhiteAccent, 1, Eight,   4.0f, 0.9f,  1.0f };
        case Break:  return { Breathe,   Gradient,    3, Fan,    16.0f, 0.25f, 0.45f };
        default:     return { Solid,     TwoTone,     0, Still,   8.0f, 0.0f,  0.0f };
    }
}
inline std::vector<int> scenePool(int scene)
{
    switch (scene)
    {
        case Groove: return { BassPulse, Chase, DoubleChase, PingPong, Wipe, CenterOut, OutCenter, OddEven, Stack };
        case Build:  return { BuildUp, Wipe, DimmerWave };
        case Drop:   return { BeatFlash, Explosion, BassPulse, OddEven, DoubleChase, CenterOut, PingPong };
        case Intro:  return { Solid, DimmerWave, Breathe };
        default:     return { Solid, Breathe, DimmerWave, Sparkle };
    }
}

// Bibliothek: Effektvarianten (Muster x Farbmodus) und eigene Module. Reine Daten, nie Programmcode.
struct Entry
{
    juce::String name, category;
    int pattern = 0, colour = 0, palette = -1, move = -1; // -1 = KI darf waehlen
    bool enabled = true, custom = false;
};
inline std::vector<Entry> builtInLibrary()
{
    std::vector<Entry> result;
    for (int p = 0; p < numPatterns; ++p)
        for (int c = 0; c < numColourModes; ++c)
        {
            const char* category = p == Strobe || p == Explosion || p == BeatFlash ? "DROP" : p == BuildUp ? "BUILD"
                                 : p == Solid || p == Breathe || p == DimmerWave || p == Sparkle ? "RUHIG" : "GROOVE";
            result.push_back({ juce::String(patternName(p)) + " / " + colourModeName(c), category, p, c });
        }
    return result;
}

// Kanalbelegung: P/p Pan grob/fein, T/t Tilt, D Dimmer, S Strobe, C Farbrad, O Gobo, R G B W A Farben, 0 frei, =NNN fester Wert.
// Kurz "PTDSRGBW" oder mit Komma "P,p,T,t,=255,D,R,G,B,0,0"
struct Channel
{
    char type = '0';
    int fixed = 0;
    std::vector<std::pair<juce::uint32, int>> colours; // Farbrad dieser Lampe (Farbe, DMX-Wert)
    std::vector<int> gobos;                            // Goborad dieser Lampe, erster = offen
};
struct Fixture
{
    int universe = 1, address = 1;
    juce::String map, name;
    std::vector<Channel> channels;
    float x = 0, y = 0, z = 0;
    bool placed = false;
    bool has(char c) const { for (auto& ch : channels) if (ch.type == c) return true; return false; }
    bool moving() const { return has('P') || has('T'); }
};
constexpr int numUniverses = 4;
inline std::vector<Channel> parseMap(const juce::String& map)
{
    std::vector<Channel> result;
    const juce::String allowed("PpTtDSCORGBWA0");
    if (map.containsAnyOf(",(") || map.startsWithChar('='))
        for (auto& part : juce::StringArray::fromTokens(map, ",", ""))
        {
            if (part.isEmpty()) continue;
            Channel c;
            if (part.startsWithChar('=')) { c.type = '='; c.fixed = juce::jlimit(0, 255, part.substring(1).getIntValue()); }
            else
            {
                if (! allowed.containsChar(part[0])) return {};
                c.type = (char) part[0];
                if (part.length() > 1)
                {
                    if ((c.type != 'C' && c.type != 'O') || part[1] != '(' || ! part.endsWithChar(')')) return {};
                    for (auto& value : juce::StringArray::fromTokens(part.substring(2, part.length() - 1), ";", ""))
                        if (c.type == 'O') c.gobos.push_back(juce::jlimit(0, 255, value.getIntValue()));
                        else if (value.containsChar(':'))
                            c.colours.push_back({ 0xff000000u | (juce::uint32) value.upToFirstOccurrenceOf(":", false, false).getHexValue32(),
                                                  juce::jlimit(0, 255, value.fromFirstOccurrenceOf(":", false, false).getIntValue()) });
                }
            }
            result.push_back(c);
        }
    else
        for (int i = 0; i < map.length(); ++i)
        {
            if (! allowed.containsChar(map[i])) return {};
            result.push_back({ (char) map[i], 0, {}, {} });
        }
    return result;
}
// Zeile: [Universe.]Adresse Belegung [@x,y,z]
inline bool parseFixture(const juce::String& line, Fixture& f)
{
    const auto t = juce::StringArray::fromTokens(line.upToFirstOccurrenceOf(" #", false, false).trim(), " \t", "");
    if (t.size() < 2) return false;
    f = {};
    f.name = line.fromFirstOccurrenceOf(" #", false, false).trim().substring(0, 60);
    if (t[0].containsChar('.')) { f.universe = t[0].upToFirstOccurrenceOf(".", false, false).getIntValue(); f.address = t[0].fromFirstOccurrenceOf(".", false, false).getIntValue(); }
    else f.address = t[0].getIntValue();
    f.map = t[1];
    f.channels = parseMap(f.map);
    if (t.size() > 2 && t[2].startsWithChar('@'))
    {
        const auto p = juce::StringArray::fromTokens(t[2].substring(1), ",", "");
        if (p.size() == 3) { f.x = p[0].getFloatValue(); f.y = p[1].getFloatValue(); f.z = p[2].getFloatValue(); f.placed = true; }
    }
    return f.universe >= 1 && f.universe <= numUniverses && f.address >= 1 && ! f.channels.empty() && f.address + (int) f.channels.size() - 1 <= 512;
}
inline std::vector<Fixture> parsePatch(const juce::String& text)
{
    std::vector<Fixture> result;
    for (auto& line : juce::StringArray::fromLines(text))
    {
        Fixture f;
        if (result.size() < 64 && parseFixture(line, f)) result.push_back(f);
    }
    return result;
}
inline juce::String writePatch(const std::vector<Fixture>& fixtures)
{
    juce::StringArray lines;
    for (auto& f : fixtures)
    {
        auto line = (f.universe > 1 ? juce::String(f.universe) + "." : juce::String()) + juce::String(f.address) + " " + f.map;
        if (f.placed) line << " @" << juce::String(f.x, 2) << "," << juce::String(f.y, 2) << "," << juce::String(f.z, 2);
        if (f.name.isNotEmpty()) line << " #" << f.name;
        lines.add(line);
    }
    return lines.joinIntoString("\n");
}
// Virtuelle Demo-Anlage zum Testen ohne Lampen
inline juce::String demoPatch()
{
    return "1 PTDSRGBW\n9 PTDSRGBW\n17 PTDSRGBW\n25 PTDSRGBW\n33 DRGBS\n38 DRGBS\n43 DRGBS\n48 DRGBS";
}
// Luis' Geraete: 2x Spot (7 Kanaele, Adresse 1 und 8), 1x Moving Head (11 Kanaele, Adresse 15).
// China-Lampen sind je nach Modell verschieden - das sind haeufige Varianten zum Ausprobieren, keine Garantie.
struct Profile { const char* name; const char* map; };
constexpr int numSpotProfiles = 3, numHeadProfiles = 5;
inline Profile spotProfile(int i)
{
    const Profile p[] { { "M: Meine Spots (Dimmer R G B, Weiss gemischt)", "DRGB000" }, { "A: Dimmer R G B Strobe Modus Tempo", "DRGBS00" },
                        { "C: R G B Dimmer Strobe Modus Tempo", "RGBDS00" } };
    return p[juce::jlimit(0, numSpotProfiles - 1, i)];
}
inline Profile headProfile(int i)
{
    // M: nach Luis' Kanaltabelle. CH7 Shutter fest auf 255 (offen ist modellabhaengig), CH8/10/11 auf 0.
    const Profile p[] { { "M: Meine Tabelle (Farbrad + Gobo)", "P,p,T,t,C,D,=255,0,O,0,0" }, { "A: Wash RGBW, Pan/Tilt fein", "P,p,T,t,0,D,R,G,B,W,0" }, { "B: Spot Farbrad + Gobo, Pan/Tilt fein", "P,p,T,t,C,O,S,D,0,0,0" },
                        { "C: Spot Farbrad + Gobo, fein am Ende", "P,T,C,O,S,D,0,0,0,p,t" }, { "D: Wash RGBW einfach", "P,T,D,R,G,B,W,0,0,0,0" } };
    return p[juce::jlimit(0, numHeadProfiles - 1, i)];
}
// 2 Spots links und rechts, 1 Moving Head oben in der Mitte
inline juce::String userPatch(int spot, int head)
{
    return juce::String("1 ") + spotProfile(spot).map + " @-3.20,0.15,-2.20 #Spot links\n8 " + spotProfile(spot).map
           + " @3.20,0.15,-2.20 #Spot rechts\n15 " + headProfile(head).map + " @0.00,0.15,-1.00 #Moving Head";
}
// Erste freie Startadresse fuer eine Lampe mit so vielen Kanaelen (0 = kein Platz)
inline int nextFreeAddress(const std::vector<Fixture>& fixtures, int universe, int length)
{
    for (int address = 1; address + length - 1 <= 512;)
    {
        int next = 0;
        for (auto& f : fixtures)
            if (f.universe == universe && address < f.address + (int) f.channels.size() && f.address < address + length)
                next = std::max(next, f.address + (int) f.channels.size());
        if (next == 0) return address;
        address = next;
    }
    return 0;
}

// Rueckgaengig / Wiederholen ueber gespeicherte Staende
struct History
{
    std::vector<juce::String> past, future;
    juce::String present;
    void observe(const juce::String& state)
    {
        if (state == present) return;
        if (present.isNotEmpty()) past.push_back(present);
        if (past.size() > 60) past.erase(past.begin());
        present = state;
        future.clear();
    }
    bool step(std::vector<juce::String>& from, std::vector<juce::String>& to)
    {
        if (from.empty()) return false;
        to.push_back(present);
        present = from.back();
        from.pop_back();
        return true;
    }
    bool back() { return step(past, future); }
    bool forward() { return step(future, past); }
};

// Farbrad: "name=DMX-Wert". Die Vorgabe sind Beispielwerte - mit Handbuch/Kanaltest anpassen.
inline const char* defaultWheel() { return "weiss=5,rot=15,gelb=25,gruen=35,blau=45,pink=55,tuerkis=65,orange=75"; }
struct WheelColour { juce::Colour colour; int value; };
inline std::vector<WheelColour> parseWheel(const juce::String& text)
{
    const std::pair<const char*, juce::uint32> names[] { { "weiss", 0xffffffff }, { "rot", 0xffff0000 }, { "orange", 0xffff8000 }, { "gelb", 0xffffee00 },
        { "gruen", 0xff00ff00 }, { "tuerkis", 0xff00ffee }, { "blau", 0xff0030ff }, { "lila", 0xff8000ff }, { "pink", 0xffff00a0 } };
    std::vector<WheelColour> result;
    for (auto& part : juce::StringArray::fromTokens(text, ",", ""))
    {
        const auto name = part.upToFirstOccurrenceOf("=", false, false).trim().toLowerCase();
        for (auto& n : names)
            if (name == n.first && part.containsChar('=')) result.push_back({ juce::Colour(n.second), juce::jlimit(0, 255, part.fromFirstOccurrenceOf("=", false, false).trim().getIntValue()) });
    }
    return result;
}

// Goborad: DMX-Werte der Gobos, der erste ist "offen". Beispielwerte, mit Handbuch/Kanaltest anpassen.
inline const char* defaultGobos() { return "0,15,30,45,60,75,90,105"; }
inline std::vector<int> parseGobos(const juce::String& text)
{
    std::vector<int> result;
    for (auto& part : juce::StringArray::fromTokens(text, ",", ""))
        if (part.trim().isNotEmpty() && part.trim().containsOnly("0123456789") && result.size() < 16) result.push_back(juce::jlimit(0, 255, part.trim().getIntValue()));
    return result;
}

// Einstellungen fuer die Pad-Funktionen
struct PadSettings
{
    bool strobeSync = true;
    int strobePerBeat = 4, dropBeats = 0; // 0 = bis zum naechsten Druck
    float strobeHz = 8.0f, strobeLevel = 1.0f;
};
// DROP BOOST: jeder Takt eine andere abgestimmte Kombination
inline Look boostLook(int bar)
{
    const Look looks[] { { BassPulse,   BeatSwap,    1, Cross,  4.0f, 0.9f,  1.0f }, { DoubleChase, ColourChase, 2, Eight,  4.0f, 0.9f,  1.0f },
                         { OddEven,     WhiteAccent, 4, Mirror, 4.0f, 0.85f, 1.0f }, { Explosion,   Split,       2, Circle, 4.0f, 0.9f,  1.0f } };
    return looks[((bar % 4) + 4) % 4];
}

struct Block { double start = 0, length = 16; int lane = SceneLane, value = Groove, fade = 0; };
using Arrangement = std::vector<Block>;
struct Path { juce::String name; std::vector<juce::Point<float>> points; }; // Pan/Tilt 0..1
struct Preset { juce::String name; Look look; };

struct Input
{
    bool playing = false, transition = false;
    double beat = 0.0, bpm = 120.0, seconds = 0.0; // beat ab erstem Taktschlag des Titels
    float low = 0, mid = 0, high = 0;              // Klangfarbe 0..1
    float energy = 1.0f;                           // Lautstaerke 0..1
    int audioFx = 0;                               // Bits: 1 Echo/Hall, 2 Roll/Trans, 4 Noise
    juce::String track;
};

// Licht-KI: regelbasiert. Entscheidet an Taktgrenzen und waehlt Effekte ohne schnelle Wiederholung.
struct AutoShow
{
    int scene = Intro, palette = 0, move = Circle, pattern = Breathe, colour = Morph;
    float avgLow = 0, barLow = 0, barHigh = 0, lastHigh = 0;
    int samples = 0, bar = -1000000, barsInScene = 0, dropStart = -100;
    int section = 0;          // zaehlt Abschnitte: neuer Szene oder alle 4 Takte -> neues Bild
    bool ownModule = false;   // eigenes Modul laeuft: Farben nicht ueberschreiben
    std::deque<int> history, recentColours;
    juce::Random random { 7 };

    void update(const Input& in, const std::vector<Entry>& library, bool allowStrobe)
    {
        if (! in.playing) return;
        const int now = (int) std::floor(in.beat / 4.0);
        if (now != bar)
        {
            const bool jumped = now != bar + 1;
            const int before = scene;
            if (samples > 0 && ! jumped) decide(barLow / samples, barHigh / samples);
            bar = now; barLow = barHigh = 0; samples = 0;
            if (scene != before && scene == Drop) dropStart = now;
            if (scene != before || barsInScene % 4 == 0) ++section;
            // neuer Effekt bei Szenenwechsel, sonst alle 4 Takte (im Drop alle 2)
            if (scene != before || history.empty() || barsInScene % (scene == Drop ? 2 : 4) == 0 || jumped) choose(library);
        }
        if (allowStrobe && scene == Drop && now == dropStart) pattern = Strobe;
        else if (pattern == Strobe) choose(library);
        barLow += in.low; barHigh += in.high; ++samples;
    }
    void choose(const std::vector<Entry>& library)
    {
        const auto pool = scenePool(scene);
        std::vector<int> candidates, fresh;
        for (int i = 0; i < (int) library.size(); ++i)
        {
            auto& e = library[(size_t) i];
            if (e.enabled && e.pattern != Strobe && std::find(pool.begin(), pool.end(), e.pattern) != pool.end()) candidates.push_back(i);
        }
        for (int c : candidates) if (std::find(history.begin(), history.end(), c) == history.end()) fresh.push_back(c);
        const auto& from = fresh.empty() ? candidates : fresh;
        if (from.empty()) { pattern = sceneLook(scene).pattern; history.push_back(-1); return; }
        const int pick = from[(size_t) random.nextInt((int) from.size())];
        history.push_back(pick);
        if (history.size() > 24) history.pop_front();
        const auto& e = library[(size_t) pick];
        pattern = e.pattern; colour = e.colour;
        ownModule = e.custom;
        // Festival-Farben je nach Stimmung, die letzten drei kommen nicht gleich wieder
        static const std::vector<int> hot { 0, 1, 2, 3, 4, 6 }, deep { 0, 6, 3, 5, 4 }, all { 0, 1, 2, 3, 4, 5, 6 };
        const auto& colours = scene == Drop || scene == Build ? hot : scene == Break || scene == Intro ? deep : all;
        std::vector<int> open;
        for (int c : colours) if (std::find(recentColours.begin(), recentColours.end(), c) == recentColours.end()) open.push_back(c);
        palette = e.palette >= 0 ? e.palette : open.empty() ? colours[0] : open[(size_t) random.nextInt((int) open.size())];
        recentColours.push_back(palette);
        if (recentColours.size() > 3) recentColours.pop_front();
        static const std::vector<int> calm { Sine, Fan, Sweep }, medium { Circle, Eight, Triangle, Mirror, Wave, Sweep, Fan }, wild { Fan, Cross, Mirror, Eight, Sweep };
        const auto& moves = scene == Drop ? wild : scene == Break || scene == Intro ? calm : medium;
        move = e.move >= 0 ? e.move : moves[(size_t) random.nextInt((int) moves.size())];
    }
    void decide(float low, float high)
    {
        if (avgLow <= 0) avgLow = low;
        const bool noBass = low < avgLow * 0.5f;
        const int before = scene;
        if (noBass) scene = high > lastHigh * 1.08f || (before == Build && high > lastHigh * 0.95f) ? Build : Break;
        else if (before == Break || before == Build || low > avgLow * 1.25f) scene = Drop;
        else if (before == Drop && barsInScene < 7) scene = Drop;
        else scene = Groove;
        barsInScene = scene == before ? barsInScene + 1 : 0;
        lastHigh = high;
        if (! noBass) avgLow += (low - avgLow) * 0.15f;
    }
    Look look() const
    {
        auto l = sceneLook(scene);
        l.pattern = pattern; l.colour = colour; l.palette = palette; l.move = move;
        return l;
    }
};

// Show fuer einen ganzen Titel vorab erzeugen (Bass/Hoehen je Takt), danach frei bearbeitbar
inline Arrangement generateShow(const std::vector<juce::Point<float>>& lowHighPerBar)
{
    AutoShow ai;
    Arrangement result;
    for (int bar = 0; bar < (int) lowHighPerBar.size(); ++bar)
    {
        // der Block beginnt genau dort, wo sich die Musik aendert
        ai.decide(lowHighPerBar[(size_t) bar].x, lowHighPerBar[(size_t) bar].y);
        const int scene = bar == 0 ? (int) Intro : ai.scene;
        if (result.empty() || result.back().value != scene) result.push_back({ bar * 4.0, 4.0, SceneLane, scene, scene == Drop || bar == 0 ? 0 : 4 });
        else result.back().length += 4.0;
    }
    return result;
}

struct Pose { juce::Colour colour; float dimmer = 0, pan = 0.5f, tilt = 0.5f; bool strobe = false; };

struct Engine
{
    std::vector<Fixture> fixtures = parsePatch(demoPatch());
    std::map<juce::String, Arrangement> arrangements;
    std::vector<Entry> library = builtInLibrary();
    std::vector<Path> paths;
    std::vector<Preset> presets;
    AutoShow ai;
    Look manual = sceneLook(Dark);
    bool aiOn = false, blackout = false, strobeOn = false, testSolo = false, allowStrobe = true, reverse = false, mirror = false;
    float master = 1.0f, panMin = 0, panMax = 1, tiltMin = 0, tiltMax = 1;
    int testUniverse = 1, testChannel = 0, testValue = 0; // Kanaltest (0 = aus)

    PadSettings pads;
    bool blackoutHeld = false, strobeHeld = false; // Pad wird gerade gehalten
    bool boostOn = false;
    int gobo = -1; // -1 = automatisch, sonst Platz auf dem Goborad
    juce::String goboText = defaultGobos();
    std::vector<int> gobos = parseGobos(defaultGobos());
    std::vector<std::pair<int, juce::uint32>> wheelHold; // Farbrad nur einmal pro Takt drehen (Mechanik ist langsam)
    juce::String wheelText = defaultWheel();
    std::vector<WheelColour> wheel = parseWheel(defaultWheel());
    double boostLeft = 0, boostElapsed = 0, lastBeat = 0;
    std::array<std::array<juce::uint8, 512>, numUniverses> dmx {};
    std::vector<Pose> poses;
    Look current;
    juce::String source = "MANUELL";

    // ---- Pad-Funktionen. Blackout hat immer Vorrang und bricht laufende Effekte ab. ----
    bool dark() const { return blackout || blackoutHeld; }
    bool strobing() const { return (strobeOn || strobeHeld) && ! dark(); }
    void stopEffects() { strobeOn = false; boostOn = false; boostLeft = 0; }
    void toggleBlackout() { blackout = ! blackout; if (blackout) stopEffects(); } // Knopf am Bildschirm
    void holdBlackout(bool down) { blackoutHeld = down; if (down) stopEffects(); } // Pad
    void toggleStrobe() { if (! dark()) strobeOn = ! strobeOn; }
    void holdStrobe(bool down) { strobeHeld = down; }
    void triggerDrop()
    {
        if (dark()) return;
        if (boostOn) { stopDrop(); return; }
        boostOn = true; boostElapsed = 0; boostLeft = pads.dropBeats;
    }
    void stopDrop() { boostOn = false; boostLeft = 0; }
    void setGobos(const juce::String& text)
    {
        const auto parsed = parseGobos(text);
        if (! parsed.empty()) { gobos = parsed; goboText = text; }
    }
    int goboValue(double beat) const
    {
        if (gobos.empty()) return 0;
        int index = gobo;
        if (index < 0)
        {
            const bool calm = current.pattern == Solid || current.pattern == Breathe;
            const int n = (int) gobos.size();
            index = calm || n < 2 ? 0 : 1 + (int) std::fmod(std::floor(std::max(0.0, beat) / (boostOn ? 4.0 : 32.0)), (double) (n - 1));
        }
        return gobos[(size_t) juce::jlimit(0, (int) gobos.size() - 1, index)];
    }
    bool strobeOpen(const Input& in) const // an/aus-Phase, hoechstens 12 Blitze pro Sekunde
    {
        double cycles = in.seconds * juce::jlimit(1.0f, 12.0f, pads.strobeHz);
        if (pads.strobeSync && in.playing)
        {
            double perBeat = juce::jlimit(1, 8, pads.strobePerBeat);
            while (perBeat > 0.5 && perBeat * in.bpm / 60.0 > 12.0) perBeat *= 0.5;
            cycles = in.beat * perBeat;
        }
        return cycles - std::floor(cycles) < 0.5;
    }
    void setWheel(const juce::String& text)
    {
        const auto parsed = parseWheel(text);
        if (! parsed.empty()) { wheel = parsed; wheelText = text; }
    }
    int wheelValue(juce::Colour c, const Channel* channel = nullptr) const
    {
        if (c.getSaturation() < 0.2f) c = juce::Colours::white;
        int best = 0; float distance = 1.0e9f;
        auto check = [&](juce::Colour w, int value)
        {
            const float r = w.getFloatRed() - c.getFloatRed(), g = w.getFloatGreen() - c.getFloatGreen(), b = w.getFloatBlue() - c.getFloatBlue();
            if (r * r + g * g + b * b < distance) { distance = r * r + g * g + b * b; best = value; }
        };
        if (channel != nullptr && ! channel->colours.empty()) for (auto& w : channel->colours) check(juce::Colour(w.first), w.second);
        else for (auto& w : wheel) check(w.colour, w.value);
        return best;
    }
    int goboIndex(double beat) const // Platz auf dem Goborad (0 = offen)
    {
        if (gobo >= 0) return gobo;
        if (current.pattern == Solid || current.pattern == Breathe) return 0;
        return 1 + (int) std::fmod(std::floor(std::max(0.0, beat) / (boostOn ? 4.0 : 32.0)), 7.0);
    }
    int goboValue(int index, const Channel* channel = nullptr) const
    {
        const auto& list = channel != nullptr && ! channel->gobos.empty() ? channel->gobos : gobos;
        if (list.empty()) return 0;
        const int n = (int) list.size();
        return list[(size_t) (index == 0 ? 0 : n < 2 ? 0 : 1 + (index - 1) % (n - 1))];
    }

    // ---- Manuell: haelt einzelne Kanaele fest, bis sie freigegeben werden ----
    std::map<int, int> held; // universe * 1000 + Kanal -> Wert
    void holdChannels(int index, const juce::String& types, const std::function<int(const Channel&)>& value)
    {
        if (index < 0 || index >= (int) fixtures.size()) return;
        const auto& f = fixtures[(size_t) index];
        for (size_t c = 0; c < f.channels.size(); ++c)
            if (types.containsChar(f.channels[c].type))
                held[f.universe * 1000 + f.address + (int) c] = juce::jlimit(0, 255, value(f.channels[c]));
    }
    bool isHeld(int index, const juce::String& types) const
    {
        const auto& f = fixtures[(size_t) index];
        for (size_t c = 0; c < f.channels.size(); ++c)
            if (types.containsChar(f.channels[c].type) && held.count(f.universe * 1000 + f.address + (int) c)) return true;
        return false;
    }
    void holdDimmer(int i, float level)
    {
        holdChannels(i, "D", [level](const Channel&) { return juce::roundToInt(level * 255); });
        holdChannels(i, "=", [](const Channel& c) { return c.fixed; });
        if (i < 0 || i >= (int) fixtures.size() || fixtures[(size_t) i].has('D')) return;
        const auto& f = fixtures[(size_t) i]; // ohne Dimmerkanal: Farbkanaele heller/dunkler
        int peak = 0;
        for (size_t c = 0; c < f.channels.size(); ++c)
            if (juce::String("RGBWA").containsChar(f.channels[c].type))
            {
                const auto it = held.find(f.universe * 1000 + f.address + (int) c);
                if (it != held.end()) peak = std::max(peak, it->second);
            }
        holdChannels(i, "RGBWA", [&](const Channel& c)
        {
            const int address = f.universe * 1000 + f.address + (int) (&c - f.channels.data());
            const auto it = held.find(address);
            const int old = peak > 0 ? (it != held.end() ? it->second : 0) : (c.type == 'W' || c.type == 'A' ? 0 : 255);
            return juce::roundToInt(old * level * 255.0f / (float) (peak > 0 ? peak : 255));
        });
    }
    void holdColour(int i, juce::Colour colour)
    {
        const bool white = i >= 0 && i < (int) fixtures.size() && fixtures[(size_t) i].has('W') && colour.getSaturation() < 0.15f;
        holdChannels(i, "RGBWA", [&](const Channel& c)
        {
            const float v = c.type == 'R' ? colour.getFloatRed() : c.type == 'G' ? colour.getFloatGreen() : c.type == 'B' ? colour.getFloatBlue()
                          : c.type == 'A' ? std::min(colour.getFloatRed(), colour.getFloatGreen()) : white ? 1.0f : 0.0f;
            return juce::roundToInt(v * 255);
        });
        holdChannels(i, "C", [&](const Channel& c) { return wheelValue(colour, &c); });
        if (i >= 0 && i < (int) fixtures.size() && ! isHeld(i, "D")) holdDimmer(i, 1.0f); // sonst sieht man nichts
    }
    void holdPosition(int i, float pan, float tilt)
    {
        if (i < 0 || i >= (int) fixtures.size() || ! fixtures[(size_t) i].moving()) return;
        const auto& head = fixtures[(size_t) i]; // Strahl soll beim Ziehen sichtbar sein
        if ((head.has('R') || head.has('G') || head.has('B')) && ! isHeld(i, "RGBWA")) holdColour(i, juce::Colours::white);
        else if (! isHeld(i, "D")) holdDimmer(i, 1.0f);
        const int p = juce::roundToInt(juce::jlimit(0.0f, 1.0f, pan) * 65535), t = juce::roundToInt(juce::jlimit(0.0f, 1.0f, tilt) * 65535);
        holdChannels(i, "PpTt", [p, t](const Channel& c) { return c.type == 'P' ? p >> 8 : c.type == 'p' ? p & 255 : c.type == 'T' ? t >> 8 : t & 255; });
    }
    void holdGobo(int i, int index) { holdChannels(i, "O", [this, index](const Channel& c) { return goboValue(index, &c); }); }
    void release(int index)
    {
        if (index < 0 || index >= (int) fixtures.size()) return;
        const auto& f = fixtures[(size_t) index];
        for (size_t c = 0; c < f.channels.size(); ++c) held.erase(f.universe * 1000 + f.address + (int) c);
    }
    void removeFixture(int index)
    {
        if (index < 0 || index >= (int) fixtures.size()) return;
        release(index);
        fixtures.erase(fixtures.begin() + index);
        poses.clear(); wheelHold.clear();
    }

    int moveCount() const { return numMoves + (int) paths.size(); }
    juce::String moveLabel(int m) const { return m < numMoves ? juce::String(moveName(m)) : m - numMoves < (int) paths.size() ? paths[(size_t) (m - numMoves)].name : juce::String("?"); }

    const Block* blockAt(const juce::String& track, double beat, int lane) const
    {
        if (auto it = arrangements.find(track); it != arrangements.end())
            for (auto b = it->second.rbegin(); b != it->second.rend(); ++b)
                if (b->lane == lane && beat >= b->start && beat < b->start + b->length) return &*b;
        return nullptr;
    }

    // Helligkeit eines Geraets im Muster
    static float patternLevel(int pattern, int i, int n, double beat, float low)
    {
        const double phase = beat - std::floor(beat);
        const int step = (int) std::floor(beat);
        const float t = (float) i / (float) std::max(1, n - 1);      // 0 links .. 1 rechts
        const float centre = std::abs(t - 0.5f) * 2.0f;
        const int m = std::max(1, n);
        auto near = [](float d, float width) { return juce::jlimit(0.08f, 1.0f, 1.0f - d / width); };
        switch (pattern)
        {
            case BassPulse:   return 0.2f + 0.8f * (float) std::pow(1.0 - phase, 2.0) * juce::jlimit(0.3f, 1.0f, low * 1.5f);
            case BeatFlash:   return phase < 0.25 ? 1.0f : 0.05f;
            case Chase:       return ((i - step) % 4 + 4) % 4 == 0 ? 1.0f : 0.1f;
            case DoubleChase: return (((i - (int) std::floor(beat * 2)) % 3) + 3) % 3 == 0 ? 1.0f : 0.08f;
            case PingPong:    return near(std::abs(t - (float) std::abs(std::fmod(beat / 2.0, 2.0) - 1.0)), 0.3f);
            case Wipe:        return i <= (int) (std::fmod(beat, 4.0) / 4.0 * m) ? 1.0f : 0.05f;
            case CenterOut:   return near(std::abs(centre - (float) phase), 0.45f);
            case OutCenter:   return near(std::abs(centre - (float) (1.0 - phase)), 0.45f);
            case OddEven:     return (i + step) % 2 == 0 ? 1.0f : 0.06f;
            case DimmerWave:  return 0.15f + 0.85f * (float) (0.5 + 0.5 * std::sin(juce::MathConstants<double>::twoPi * (beat / 4.0 - t)));
            case Sparkle:     { juce::Random r((juce::int64) std::floor(beat * 8.0) * 977 + i * 131); return r.nextFloat() > 0.72f ? 1.0f : 0.06f; }
            case BuildUp:     { const double progress = std::fmod(beat, 16.0) / 16.0, rate = progress < 0.5 ? 1.0 : progress < 0.75 ? 2.0 : 4.0;
                                return std::fmod(beat * rate, 1.0) < 0.5 ? (float) (0.35 + 0.65 * progress) : 0.05f; }
            case Explosion:   { const float front = (float) std::fmod(beat, 4.0); return juce::jlimit(0.1f, 1.0f, centre <= front * 2.0f ? 1.0f - front / 4.5f : 0.0f); }
            case Strobe:      return std::fmod(beat * 4.0, 1.0) < 0.5 ? 1.0f : 0.0f;
            case Breathe:     return 0.25f + 0.75f * (float) (0.5 - 0.5 * std::cos(juce::MathConstants<double>::twoPi * beat / 8.0));
            case Stack:       return i < (step % m) + 1 ? 1.0f : 0.05f;
            default:          return 1.0f;
        }
    }
    static juce::Colour patternColour(int mode, int palette, int i, int n, double beat, float energy)
    {
        const auto a = paletteColour(palette, 0), b = paletteColour(palette, 1);
        const int step = (int) std::floor(beat);
        const double m = std::max(1, n);
        switch (mode)
        {
            case BeatSwap:     return step % 2 == 0 ? a : b;
            case Morph:        return a.interpolatedWith(b, (float) (0.5 + 0.5 * std::sin(juce::MathConstants<double>::twoPi * beat / 16.0)));
            case ColourChase:  return (((i - step) % 3) + 3) % 3 == 0 ? b : a;
            case Gradient:     return a.interpolatedWith(b, (float) (i / std::max(1.0, m - 1)));
            case Rainbow:      return juce::Colour::fromHSV((float) std::fmod(beat / 16.0 + i / m, 1.0), 1.0f, 1.0f, 1.0f);
            case Split:        return i * 2 < n ? a : b;
            case EnergyColour: return a.interpolatedWith(b, juce::jlimit(0.0f, 1.0f, energy));
            case WhiteAccent:  return beat - std::floor(beat) < 0.15 ? juce::Colours::white : a;
            case BarColour:    return paletteColour(palette, (int) std::floor(beat / 4.0));
            default:           return i % 2 == 0 ? a : b;
        }
    }

    juce::Point<float> movePosition(int move, double beat, int index, int count, float speed, float size) const
    {
        const double twoPi = juce::MathConstants<double>::twoPi;
        const double dir = reverse ? -1.0 : 1.0;
        const double off = (double) index / std::max(1, count);
        const double turn = dir * beat / std::max(1.0f, speed);
        const float spread = count > 1 ? (float) index / (count - 1) * 2 - 1 : 0.0f;
        const float side = index * 2 < count ? 1.0f : -1.0f;
        const double a = twoPi * (turn + off);
        float x = 0, y = 0;
        if (move >= numMoves && move - numMoves < (int) paths.size())
        {
            const auto& pts = paths[(size_t) (move - numMoves)].points;
            if (pts.size() > 1)
            {
                double f = std::fmod(turn + off, 1.0); if (f < 0) f += 1.0;
                const double p = f * (double) (pts.size() - 1);
                const int k = std::min((int) pts.size() - 2, (int) p);
                const auto point = pts[(size_t) k] + (pts[(size_t) k + 1] - pts[(size_t) k]) * (float) (p - k);
                x = (point.x - 0.5f) * 2; y = (point.y - 0.5f) * 2;
            }
        }
        else switch (move)
        {
            case Circle:   x = (float) std::cos(a); y = (float) std::sin(a); break;
            case Eight:    x = (float) std::sin(a); y = (float) std::sin(a * 2.0); break;
            case Sine:     x = (float) std::sin(a); y = (float) std::sin(a * 3.0) * 0.35f; break;
            case Triangle: { double f = std::fmod(turn + off, 1.0); if (f < 0) f += 1; const double p = f * 3; const float u = (float) (p - std::floor(p));
                             const juce::Point<float> c[] { { 0, -1 }, { 1, 0.7f }, { -1, 0.7f }, { 0, -1 } }; const int k = std::min(2, (int) p);
                             x = c[k].x + (c[k + 1].x - c[k].x) * u; y = c[k].y + (c[k + 1].y - c[k].y) * u; break; }
            case Fan:      x = spread * (float) (0.5 + 0.5 * std::sin(twoPi * turn)); break;
            case Sweep:    x = (float) std::sin(twoPi * turn); break;
            case Mirror:   x = side * (float) std::sin(twoPi * turn); y = (float) std::cos(twoPi * turn) * 0.5f; break;
            case Wave:     y = (float) std::sin(a); break;
            case Cross:    x = side * (float) std::sin(twoPi * turn); y = x * side * 0.6f; break;
            case Random:
            {
                const double seg = beat / 4.0, f = seg - std::floor(seg);
                const float s = (float) (f * f * (3 - 2 * f)); // weich von Ziel zu Ziel
                juce::Random r1((juce::int64) std::floor(seg) * 7919 + index * 101), r2((juce::int64) (std::floor(seg) + 1) * 7919 + index * 101);
                const float x1 = r1.nextFloat() * 2 - 1, y1 = r1.nextFloat() * 2 - 1, x2 = r2.nextFloat() * 2 - 1, y2 = r2.nextFloat() * 2 - 1;
                x = x1 + (x2 - x1) * s; y = y1 + (y2 - y1) * s; break;
            }
            default:       x = spread * 0.3f; break;
        }
        if (mirror && side < 0) x = -x;
        return { juce::jlimit(panMin, std::max(panMin, panMax), 0.5f + x * size * 0.5f),
                 juce::jlimit(tiltMin, std::max(tiltMin, tiltMax), 0.5f + y * size * 0.5f) };
    }

    void render(const Input& in)
    {
        ai.update(in, library, allowStrobe); // laeuft immer mit, auch wenn etwas anderes Vorrang hat
        const double beat = in.playing ? in.beat : in.seconds * 2.0;
        float fade = 1.0f;
        if (aiOn) { current = in.playing ? ai.look() : sceneLook(Intro); source = in.playing ? "KI" : "WARTET"; }
        else { current = manual; source = "MANUELL"; }
        if (in.playing)
        {
            auto apply = [&](const Block& b) { if (b.fade > 0) fade = std::min(fade, juce::jlimit(0.0f, 1.0f, (float) ((in.beat - b.start) / b.fade))); source = "ARRANGEMENT"; };
            if (auto* b = blockAt(in.track, in.beat, SceneLane))  { current = sceneLook(b->value); apply(*b); }
            if (auto* b = blockAt(in.track, in.beat, EffectLane)) { current.pattern = b->value; if (current.level <= 0) current.level = 1; apply(*b); }
            if (auto* b = blockAt(in.track, in.beat, ColourLane)) { current.palette = b->value; apply(*b); }
            if (auto* b = blockAt(in.track, in.beat, MoveLane))   { current.move = b->value; if (current.size <= 0) current.size = 0.6f; apply(*b); }
        }
        // leise Musik = wenig Licht, Drop = voll
        float intensity = 1.0f;
        if (source == "KI")
        {
            const float e = juce::jlimit(0.0f, 1.0f, in.energy);
            intensity = e < 0.02f ? 0.0f : 0.15f + 0.85f * e * e;
            if (ai.scene == Drop && e > 0.5f) intensity = 1.0f;
            current.size *= 0.5f + 0.5f * e;
        }

        const double step = juce::jlimit(0.0, 1.0, beat - lastBeat); // Deckwechsel darf nicht springen
        lastBeat = beat;
        if (boostOn)
        {
            boostElapsed += step;
            if (boostLeft > 0) { boostLeft = std::max(0.0, boostLeft - step); if (boostLeft <= 0) boostOn = false; }
        }

        const int n = (int) fixtures.size();
        int movers = 0;
        for (auto& f : fixtures) movers += f.moving() ? 1 : 0;

        auto compute = [&](const Look& look, float level, bool audioFx)
        {
            std::vector<Pose> result((size_t) n);
            int mover = 0;
            for (int i = 0; i < n; ++i)
            {
                auto& p = result[(size_t) i];
                p.colour = patternColour(look.colour, look.palette, i, n, beat, in.energy);
                float d = patternLevel(look.pattern, i, n, beat, in.playing ? in.low : 1.0f);
                if (audioFx)
                {
                    if (in.audioFx & 1) d = std::max(d, 0.5f * (float) (0.5 + 0.5 * std::sin(beat * 1.5 + i)));  // Echo/Hall: nachleuchten
                    if (in.audioFx & 2) d *= std::fmod(beat * 4.0, 1.0) < 0.5 ? 1.0f : 0.2f;                   // Roll/Trans: stottern
                    if (in.audioFx & 4) d *= patternLevel(Sparkle, i, n, beat, 1.0f) * 0.7f + 0.3f;            // Noise: flimmern
                    if (in.transition) p.colour = p.colour.interpolatedWith(paletteColour(look.palette + 1, i), (float) (0.5 + 0.5 * std::sin(beat * 0.8)));
                }
                p.dimmer = d * look.level * level;
                if (fixtures[(size_t) i].moving())
                {
                    const auto pos = movePosition(look.move, beat, mover++, movers, look.speed, look.size);
                    p.pan = pos.x; p.tilt = pos.y;
                }
            }
            return result;
        };

        const auto before = poses;
        poses = compute(current, fade * intensity, source == "KI");
        if (source == "KI" && in.playing && intensity > 0) festival(beat, intensity);
        if (boostOn)
        {
            // mit fester Laenge: letzte 4 Beats weich zurueck
            const float mix = boostLeft > 0 ? (float) juce::jlimit(0.0, 1.0, boostLeft / 4.0) : 1.0f;
            const Look look = boostLook((int) (boostElapsed / 4.0));
            auto boost = compute(look, 1.0f, false);
            const float pulse = 0.6f + 0.4f * (float) std::pow(1.0 - (beat - std::floor(beat)), 2.0) * juce::jlimit(0.5f, 1.0f, in.playing ? in.low * 1.5f : 1.0f);
            for (int i = 0; i < n; ++i)
            {
                auto& p = poses[(size_t) i];
                const auto& q = boost[(size_t) i];
                p.colour = p.colour.interpolatedWith(q.colour, mix);
                p.dimmer += (std::min(1.0f, q.dimmer * pulse * 1.15f) - p.dimmer) * mix;
                p.pan += (q.pan - p.pan) * mix; p.tilt += (q.tilt - p.tilt) * mix;
            }
            current = look; source = "DROP BOOST";
        }

        const bool open = strobeOpen(in);
        for (auto& u : dmx) u.fill(0);
        for (int i = 0; i < n; ++i)
        {
            auto& p = poses[(size_t) i];
            if (strobing()) { p.colour = juce::Colours::white; p.dimmer = open ? juce::jlimit(0.0f, 1.0f, pads.strobeLevel) : 0.0f; p.strobe = true; }
            p.dimmer *= master;
            if (dark())
            {
                p.dimmer = 0;
                if (i < (int) before.size()) { p.pan = before[(size_t) i].pan; p.tilt = before[(size_t) i].tilt; } // Koepfe stehen still
            }
            wheelHold.resize((size_t) n, { -1, 0 });
            const int key = (int) std::floor(std::max(0.0, beat) / 4.0) * 16 + (strobing() || p.colour == juce::Colours::white ? numPalettes : current.palette);
            auto& hold = wheelHold[(size_t) i];
            if (hold.first != key) hold = { key, p.colour.getARGB() };
            write(fixtures[(size_t) i], p, juce::Colour(hold.second), goboIndex(beat));
        }
        for (auto& [address, value] : held) // manuell schlaegt KI, aber nicht Blackout/Strobe (Position immer)
        {
            const int u = address / 1000, c = address % 1000;
            if (u < 1 || u > numUniverses || c < 1 || c > 512) continue;
            bool position = false;
            for (auto& f : fixtures)
                if (f.universe == u && c >= f.address && c < f.address + (int) f.channels.size())
                    position = juce::String("PpTt").containsChar(f.channels[(size_t) (c - f.address)].type);
            if (position || (! dark() && ! strobing())) dmx[(size_t) u - 1][(size_t) c - 1] = (juce::uint8) value;
        }
        if (dark()) source = "BLACKOUT";
        else if (testChannel >= 1 && testChannel <= 512 && testUniverse >= 1 && testUniverse <= numUniverses)
        {
            if (testSolo) for (auto& u : dmx) u.fill(0);
            dmx[(size_t) testUniverse - 1][(size_t) testChannel - 1] = (juce::uint8) juce::jlimit(0, 255, testValue);
        }
    }

    // Festival-Gefuehl: Aufbau wird schneller, Drop und Groove wechseln alle 4 Takte das Bild
    static juce::Colour party(int i)
    {
        const juce::uint32 c[] { 0xffff0000, 0xff0030ff, 0xff00ff30, 0xffff00a0, 0xff00ffee, 0xffffee00, 0xff8000ff, 0xffff7000 };
        return juce::Colour(c[((i % 8) + 8) % 8]);
    }
    void festival(double beat, float intensity)
    {
        const double inBar = beat - std::floor(beat / 4.0) * 4.0;
        const int count = (int) std::floor(std::max(0.0, beat));
        const float decay = (float) (beat - std::floor(beat));
        if (ai.scene == Build)
        {
            const float progress = (float) juce::jlimit(0.0, 1.0, (ai.barsInScene * 4.0 + inBar) / 16.0);
            const double rate = progress < 0.4f ? 1.0 : progress < 0.75f || ! allowStrobe ? 2.0 : 4.0;
            const bool on = std::fmod(beat * rate, 1.0) < 0.5;
            for (auto& p : poses)
            {
                p.dimmer = intensity * (on ? 0.45f + 0.55f * progress : 0.06f);
                p.colour = p.colour.interpolatedWith(juce::Colours::white, juce::jlimit(0.0f, 1.0f, (progress - 0.6f) * 2.5f));
                p.tilt = juce::jlimit(tiltMin, std::max(tiltMin, tiltMax), 0.85f - 0.35f * progress); // Koepfe richten sich auf
            }
            return;
        }
        if (ai.scene != Drop && ai.scene != Groove) return;
        const bool drop = ai.scene == Drop;
        const int variant = ai.ownModule ? 0 : ai.section % 4, start = ai.section * 3; // jedes Mal andere Farben
        for (int i = 0; i < (int) poses.size(); ++i)
        {
            auto& p = poses[(size_t) i];
            if (variant == 1) // jede Lampe eigene Farbe, wandert weiter
            {
                p.colour = party(start + i * 3 + (drop ? count : count / 4));
                p.dimmer = intensity * (1.0f - (drop ? 0.5f : 0.25f) * decay);
            }
            else if (variant == 2) // Spots im Wechsel, Head in Gegenfarbe
            {
                const bool head = fixtures[(size_t) i].moving();
                p.colour = party(start + (head ? 4 : 0) + count / 8 * 2);
                p.dimmer = intensity * (head || (count + i) % 2 == 0 ? 1.0f : 0.05f);
            }
            else if (variant == 3 && drop) // alle zusammen, jeder Beat eine neue Farbe
            {
                p.colour = party(start + count * 3);
                p.dimmer = intensity * (1.0f - 0.75f * decay);
            }
        }
        if (drop && ai.barsInScene % 16 == 0 && inBar < 1.0)
            for (auto& p : poses) { p.colour = juce::Colours::white; p.dimmer = intensity * (float) (1.0 - 0.3 * inBar); }
    }

    void write(const Fixture& f, const Pose& p, juce::Colour wheelNow, int goboNow)
    {
        const bool hasDimmer = f.has('D');
        const float scale = hasDimmer ? 1.0f : p.dimmer; // ohne Dimmerkanal ueber die Farben dimmen
        const bool white = f.has('W') && p.colour.getSaturation() < 0.15f;
        auto& u = dmx[(size_t) f.universe - 1];
        for (size_t c = 0; c < f.channels.size(); ++c)
        {
            float v = 0;
            const int pan16 = juce::roundToInt(p.pan * 65535.0f), tilt16 = juce::roundToInt(p.tilt * 65535.0f);
            switch (f.channels[c].type)
            {
                case 'P': v = (float) (pan16 >> 8) / 255.0f; break;
                case 'p': v = (float) (pan16 & 255) / 255.0f; break;
                case 'T': v = (float) (tilt16 >> 8) / 255.0f; break;
                case 't': v = (float) (tilt16 & 255) / 255.0f; break;
                case 'D': v = p.dimmer; break;
                case 'C': v = (float) wheelValue(wheelNow, &f.channels[c]) / 255.0f; break;
                case 'O': v = (float) goboValue(goboNow, &f.channels[c]) / 255.0f; break;
                case 'R': v = p.colour.getFloatRed() * scale; break;
                case 'G': v = p.colour.getFloatGreen() * scale; break;
                case 'B': v = p.colour.getFloatBlue() * scale; break;
                case 'A': v = std::min(p.colour.getFloatRed(), p.colour.getFloatGreen()) * scale; break;
                case 'W': v = white ? scale : 0.0f; break;
                case '=': v = (float) f.channels[c].fixed / 255.0f; break;
                default: break;
            }
            const char type = f.channels[c].type;
            if (dark() && type != 'P' && type != 'p' && type != 'T' && type != 't') v = 0; // nur die Position bleibt
            u[(size_t) f.address - 1 + c] = (juce::uint8) juce::roundToInt(juce::jlimit(0.0f, 1.0f, v) * 255.0f);
        }
    }

    // Was tatsaechlich ausgegeben wird (fuer die 3D-Vorschau)
    Pose decode(const Fixture& f) const
    {
        const auto& u = dmx[(size_t) f.universe - 1];
        float r = 0, g = 0, b = 0, w = 0, a = 0, d = 1;
        int ph = 128, pl = 0, th = 128, tl = 0;
        Pose p;
        juce::Colour fromWheel = juce::Colours::white;
        for (size_t c = 0; c < f.channels.size(); ++c)
        {
            const int raw = u[(size_t) f.address - 1 + c];
            const float v = raw / 255.0f;
            switch (f.channels[c].type)
            {
                case 'P': ph = raw; break; case 'p': pl = raw; break; case 'T': th = raw; break; case 't': tl = raw; break;
                case 'D': d = v; break; case 'R': r = v; break; case 'G': g = v; break; case 'B': b = v; break;
                case 'W': w = v; break; case 'A': a = v; break;
                case 'C':
                    if (f.channels[c].colours.empty()) { for (auto& entry : wheel) if (entry.value == raw) fromWheel = entry.colour; }
                    else for (auto& entry : f.channels[c].colours) if (entry.second == raw) fromWheel = juce::Colour(entry.first);
                    break;
                default: break;
            }
        }
        const float red = std::min(1.0f, r + w + a), green = std::min(1.0f, g + w + a * 0.6f), blue = std::min(1.0f, b + w);
        const float peak = std::max({ red, green, blue });
        const bool colours = f.has('R') || f.has('G') || f.has('B') || f.has('W');
        p.colour = ! colours ? (f.has('C') ? fromWheel : juce::Colours::white) : peak > 0 ? juce::Colour::fromFloatRGBA(red / peak, green / peak, blue / peak, 1) : juce::Colours::black;
        p.dimmer = colours ? d * peak : f.has('D') ? d : 0.0f;
        p.pan = (float) (ph * 256 + pl) / 65535.0f; p.tilt = (float) (th * 256 + tl) / 65535.0f;
        return p;
    }

    // ---- Module austauschen (nur Daten) ----
    juce::String exportModules() const
    {
        juce::Array<juce::var> custom;
        for (auto& e : library)
            if (e.custom)
            {
                auto* o = new juce::DynamicObject();
                o->setProperty("name", e.name); o->setProperty("category", e.category);
                o->setProperty("v", juce::Array<juce::var> { e.pattern, e.colour, e.palette, e.move });
                custom.add(o);
            }
        auto* root = new juce::DynamicObject();
        root->setProperty("modules", custom);
        return juce::JSON::toString(juce::var(root));
    }
    int importModules(const juce::String& text)
    {
        const auto root = juce::JSON::parse(text);
        int added = 0;
        if (auto* a = root["modules"].getArray())
            for (auto& o : *a)
            {
                const auto v = o["v"];
                if (v.size() != 4 || library.size() > 600) continue;
                library.push_back({ o["name"].toString().substring(0, 60), o["category"].toString().substring(0, 30),
                                    juce::jlimit(0, numPatterns - 1, (int) v[0]), juce::jlimit(0, numColourModes - 1, (int) v[1]),
                                    juce::jlimit(-1, numPalettes - 1, (int) v[2]), juce::jlimit(-1, numMoves - 1, (int) v[3]), true, true });
                ++added;
            }
        return added;
    }

    // ---- Speichern / Laden (reine Daten) ----
    static juce::var lookToVar(const Look& l)
    {
        juce::Array<juce::var> a { l.pattern, l.colour, l.palette, l.move, l.speed, l.size, l.level };
        return a;
    }
    static Look lookFromVar(const juce::var& v)
    {
        Look l;
        if (v.size() == 7)
        {
            l.pattern = juce::jlimit(0, numPatterns - 1, (int) v[0]); l.colour = juce::jlimit(0, numColourModes - 1, (int) v[1]);
            l.palette = juce::jlimit(0, numPalettes - 1, (int) v[2]); l.move = std::max(0, (int) v[3]);
            l.speed = (float) v[4]; l.size = (float) v[5]; l.level = (float) v[6];
        }
        return l;
    }
    juce::String save() const
    {
        auto obj = [] { return new juce::DynamicObject(); };
        auto* root = obj();
        root->setProperty("patch", writePatch(fixtures));
        juce::Array<juce::var> shows, moves, custom, off, pre;
        for (auto& [track, blocks] : arrangements)
            for (auto& b : blocks) { auto* o = obj(); o->setProperty("t", track); o->setProperty("v", juce::Array<juce::var> { b.start, b.length, b.lane, b.value, b.fade }); shows.add(o); }
        for (auto& p : paths)
        {
            auto* o = obj(); juce::Array<juce::var> pts;
            for (auto& q : p.points) { pts.add(q.x); pts.add(q.y); }
            o->setProperty("name", p.name); o->setProperty("points", pts); moves.add(o);
        }
        for (auto& e : library)
        {
            if (! e.enabled) off.add(e.name);
            if (e.custom) { auto* o = obj(); o->setProperty("name", e.name); o->setProperty("category", e.category);
                            o->setProperty("v", juce::Array<juce::var> { e.pattern, e.colour, e.palette, e.move }); custom.add(o); }
        }
        for (auto& p : presets) { auto* o = obj(); o->setProperty("name", p.name); o->setProperty("look", lookToVar(p.look)); pre.add(o); }
        juce::Array<juce::var> hands;
        for (auto& [address, value] : held) { hands.add(address); hands.add(value); }
        root->setProperty("held", hands);
        root->setProperty("manual", lookToVar(manual));
        root->setProperty("pads", juce::Array<juce::var> { pads.strobeSync, pads.strobePerBeat, pads.strobeHz, pads.strobeLevel, pads.dropBeats, wheelText, goboText });
        root->setProperty("shows", shows); root->setProperty("paths", moves); root->setProperty("modules", custom);
        root->setProperty("off", off); root->setProperty("presets", pre);
        root->setProperty("options", juce::Array<juce::var> { aiOn, allowStrobe, reverse, mirror, panMin, panMax, tiltMin, tiltMax, master });
        return juce::JSON::toString(juce::var(root));
    }
    bool load(const juce::String& text)
    {
        const auto root = juce::JSON::parse(text);
        if (! root.isObject()) return false;
        const auto patch = parsePatch(root["patch"].toString());
        if (root.hasProperty("patch")) { fixtures = patch; poses.clear(); wheelHold.clear(); }
        held.clear();
        const auto hands = root["held"];
        for (int i = 0; i + 1 < hands.size(); i += 2) held[(int) hands[i]] = juce::jlimit(0, 255, (int) hands[i + 1]);
        if (root.hasProperty("manual")) manual = lookFromVar(root["manual"]);
        auto each = [&](const char* key, auto fn) { if (auto* a = root[key].getArray()) for (auto& v : *a) fn(v); };
        arrangements.clear(); paths.clear(); presets.clear(); library = builtInLibrary();
        each("shows", [&](const juce::var& o) { const auto v = o["v"]; if (v.size() == 5)
            arrangements[o["t"].toString()].push_back({ (double) v[0], juce::jmax(1.0, (double) v[1]), juce::jlimit(0, numLanes - 1, (int) v[2]), std::max(0, (int) v[3]), (int) v[4] }); });
        for (auto& [track, blocks] : arrangements)
            for (auto& b : blocks)
                b.value = juce::jlimit(0, b.lane == SceneLane ? numScenes - 1 : b.lane == EffectLane ? numPatterns - 1 : b.lane == ColourLane ? numPalettes - 1 : 1000, b.value);
        each("paths", [&](const juce::var& o) { Path p { o["name"].toString(), {} }; const auto v = o["points"];
            for (int i = 0; i + 1 < v.size() && i < 2000; i += 2) p.points.push_back({ juce::jlimit(0.0f, 1.0f, (float) v[i]), juce::jlimit(0.0f, 1.0f, (float) v[i + 1]) });
            if (p.points.size() > 1) paths.push_back(p); });
        each("modules", [&](const juce::var& o) { const auto v = o["v"]; if (v.size() == 4)
            library.push_back({ o["name"].toString(), o["category"].toString(), juce::jlimit(0, numPatterns - 1, (int) v[0]), juce::jlimit(0, numColourModes - 1, (int) v[1]),
                                juce::jlimit(-1, numPalettes - 1, (int) v[2]), std::max(-1, (int) v[3]), true, true }); });
        std::set<juce::String> off;
        each("off", [&](const juce::var& v) { off.insert(v.toString()); });
        for (auto& e : library) e.enabled = off.count(e.name) == 0;
        each("presets", [&](const juce::var& o) { presets.push_back({ o["name"].toString(), lookFromVar(o["look"]) }); });
        const auto q = root["pads"];
        if (q.size() >= 6)
        {
            pads.strobeSync = q[0]; pads.strobePerBeat = juce::jlimit(1, 8, (int) q[1]); pads.strobeHz = juce::jlimit(1.0f, 12.0f, (float) q[2]);
            pads.strobeLevel = juce::jlimit(0.0f, 1.0f, (float) q[3]); if (q.size() >= 7) pads.dropBeats = juce::jlimit(0, 64, (int) q[4]); // aeltere Staende: bis zum naechsten Druck
            setWheel(q[5].toString());
            if (q.size() >= 7) setGobos(q[6].toString());
        }
        const auto o = root["options"];
        if (o.size() == 9)
        {
            aiOn = o[0]; allowStrobe = o[1]; reverse = o[2]; mirror = o[3];
            panMin = o[4]; panMax = o[5]; tiltMin = o[6]; tiltMax = o[7]; master = o[8];
        }
        ai.history.clear();
        return true;
    }
};
}
