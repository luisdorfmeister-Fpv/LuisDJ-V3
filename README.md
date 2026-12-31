# LuisDJ

![LuisDJ](assets/cover.png)

Einfaches DJ-Programm fuer Pioneer DDJ-FLX6 und DDJ-200 (C++ / JUCE 8).

## Windows 10 (64 Bit): so kommst du zur LuisDJ.exe
1. Auf github.com anmelden, **New repository**, Namen `luisdj` eingeben, **Create repository**.
2. ZIP auf dem PC entpacken. Auf GitHub **uploading an existing file** anklicken und den INHALT
   des Ordners `luisdj` ins Fenster ziehen, dann **Commit changes**.
3. Den Ordner `.github` pruefen: Fehlt er im Repository, dann **Add file > Create new file**,
   als Namen `.github/workflows/build.yml` eintippen und den Inhalt der Datei hineinkopieren.
4. Reiter **Actions** > "Windows 10" abwarten (gruener Haken, ca. 10-20 Minuten).
5. Den Lauf anklicken, unten **LuisDJ-Windows10** herunterladen, entpacken, `LuisDJ.exe` starten.
   Meldet Windows "Der Computer wurde geschuetzt": **Weitere Informationen > Trotzdem ausfuehren**.
   (Die Meldung kommt, weil die Datei nicht signiert ist.)

DDJ-FLX6: vorher den Treiber von der Pioneer-DJ-Seite installieren.

## Lokal bauen (Visual Studio 2022 mit C++ und CMake)
    cmake -B build -A x64
    cmake --build build --config Release

## Neu in 1.0
- Eigenes LuisDJ-Design mit Logo, Startbild und App-Symbol.
- **VISUALIZER:** eigenes Fenster. Klick = Stil (Balken, Kreis, Welle), F oder Rechtsklick = Vollbild, Esc = zu.
- Titel aus der Liste (oder aus dem Explorer) auf ein Deck ziehen; Samples auf ein Pad ziehen.
- Titelsuche, Hilfe-Knopf, Audio und "MIDI lernen" unter "Einstellungen".

## 1.6.1
Die KI-Show wechselt alle 4 Takte das Bild (mehr Farben, nicht nur Rot mit Weiss). Der Moving Head steht am Boden;
im MANUELL-Feld ziehen bewegt den Strahl auf der Buehne (die Vorschau ist eine Naeherung, je nach Aufbau der Lampe).

## 1.6 - Lampenbibliothek, Manuell, Rueckgaengig, Interface-Erkennung
Oben: **+ LAMPE** (QLC+-Bibliothek durchsuchen, Modus und Anzahl waehlen, Hinzufuegen - Adresse wird vorgeschlagen)
und **MANUELL** (Fader, Farben, Pan/Tilt, Gobo je Lampe; "FREI" gibt an die KI zurueck).
**RUECKGAENGIG / WIEDERHOLEN** im Light Mode (Strg+Z / Strg+Y).
Beim Anstecken eines USB-DMX-Interfaces erscheint eine Animation und die Ausgabe wird eingeschaltet
(FTDI-Kabel / Enttec Pro, uDMX). uDMX braucht den Treiber WinUSB (mit dem Programm Zadig installieren).
CH340-Adapter werden nur gemeldet. Die Lampenbibliothek stammt aus QLC+ (Apache-Lizenz 2.0, siehe NOTICE.txt).
Neu erzeugen: `python3 tools/convert_qlc.py <qlcplus>/resources/fixtures assets/fixtures.gz`.

## 1.5 - HOT CUE LIGHT, LIGHT MODE und AUTO LIGHT
Beim Start siehst du die normale DJ-Ansicht. Oben: **LIGHT MODE** (F2, zurueck mit F1) und **AUTO LIGHT** (F3).
Die Musik laeuft beim Umschalten weiter.

### Testen ohne Lampen
DMX bleibt auf "DMX aus". Titel starten, AUTO LIGHT an, LIGHT MODE: die 3D-Buehne zeigt genau die DMX-Werte.
Unter "DMX + LAMPEN" siehst du alle 512 Kanaele.

### DMX mit deinen Geraeten
| Ausgabe | Eintragen | Hinweis |
|---|---|---|
| Art-Net | IP des Knotens (leer = Broadcast) | Start-Universe 0 |
| sACN / E1.31 | leer = Multicast | ab Universe 1 |
| Enttec DMX USB Pro / DMXking | COM-Port (Geraete-Manager) | nur Universe 1 |
| Open DMX USB (FTDI-Kabel) | COM-Port | nur Windows, Timing weniger stabil |
| ueber QLC+ | Art-Net, 127.0.0.1 | in QLC+ beim Universe ArtNet als Input waehlen und Passthrough einschalten |

Andere Interfaces (z. B. uDMX, Velleman, Peperoni) steuert Luis DJ nicht direkt an - dafuer den Weg ueber QLC+ nehmen.

Deine Geraete: unter "DMX + LAMPEN" je eine Variante fuer Spot (7 Kanaele) und Moving Head (11 Kanaele) waehlen,
dann "Meine Lampen" (Adressen 001, 008, 015). Die Varianten sind nur haeufige Belegungen. Passt keine, traegst du
die Belegung selbst ein
(P/p Pan grob/fein, T/t Tilt, D Dimmer, S Strobe, R G B W A, 0 frei, =NNN fester Wert, mit Komma getrennt).
Ohne Handbuch: DMX-Ausgabe einschalten, Haken "nur Testkanal", Kanal eingeben und den Regler schieben
(Spot 1: Kanaele 1-7, Spot 2: 8-14, Head: 15-25) und notieren, was passiert.
Lampen muessen auf DMX-Modus und die jeweilige Startadresse gestellt sein.

### HOT CUE LIGHT (Reiter "PADS + MIDI")
Controller auf Pad-Modus HOT CUE, "Pad zuweisen" klicken, Pad druecken - je eins fuer BLACKOUT, STROBE, DROP BOOST.
- **BLACKOUT** und **STROBE**: nur solange das Pad gehalten wird.
- **DROP BOOST**: druecken = an, nochmal druecken = aus (wahlweise feste Laenge 8/16/32 Beats).
Die Knoepfe am Bildschirm schalten an/aus. Ohne Zuweisung aendert sich nichts an den Pads. Blackout hat Vorrang.

### LED PAR 7 Kanaele (Adresse 1 und 8)
Variante "M: Meine Tabelle": CH1 Dimmer, CH2 Rot, CH3 Gruen, CH4 Blau, CH5-7 bleiben 0 (keine weisse LED,
Weiss wird aus Rot+Gruen+Blau gemischt). Das Strobe macht Luis DJ ueber den Dimmer.

### Moving Head mit Gobo und Farbrad
Variante "M: Meine Tabelle": CH1 Pan, CH2 Pan fein, CH3 Tilt, CH4 Tilt fein, CH5 Farbrad, CH6 Dimmer,
CH7 Shutter (fest 255), CH8 Split-Farbe (0), CH9 Gobo, CH10 Gobo-Rotation (0), CH11 Funktion/Reset (0).
Bleibt der Head dunkel oder blitzt er dauernd, den Wert =255 in seiner Zeile aendern (Handbuch/Kanaltest).
Das Strobe macht Luis DJ ueber den Dimmer (CH6). Farbrad- und Gobo-Werte sind Beispiele: pruefen und unter
"DMX + LAMPEN" eintragen. Das Farbrad dreht hoechstens einmal pro Takt.
Gobo-Wahl im Reiter "EFFEKTE + FARBEN" (AUTO, OFFEN, 1-7). Die 3D-Vorschau zeigt keine Gobos.

### Licht-KI
Regelbasiert (kein neuronales Netz): Bass und Hoehen je Takt ergeben Groove, Break, Build, Drop.
Leise Musik = wenig Licht, Drop = volle Helligkeit. Vorrang: Blackout > Arrangement > KI > manuell.
Der Haken "KI darf Strobe" schaltet den Strobe-Takt beim Drop ab.
Strobe kann bei empfindlichen Personen Anfaelle ausloesen.

### Neue Effekte und Module
- Ohne Programmieren: Look einstellen, Reiter MODULE, "Neu aus aktuellem Look". Export/Import als .luismodule.
- Eigene Bewegungen: Reiter BEWEGUNG, mit der Maus zeichnen, speichern.
- Im Code (Source/Light.h): Muster in `patternName` und `patternLevel` ergaenzen und in `scenePool` eintragen.
  Farbmodi in `patternColour`, Bewegungen in `movePosition`.

### Ordner
Source/ Engine.h, Effects.h (Audio) - Midi.h - Main.cpp (DJ) - Light.h (Licht-Engine) - LightShared.h (Verbindung zur Audioanalyse) -
Dmx.h, Serial.cpp (Ausgabe) - LightView.h, LightPages.h, Stage.h, Nav.h (Oberflaeche); tests/ Selbsttests.

## 1.1
Flaches Design im Stil klassischer DJ-Software, virtuelle Plattenteller, Ordner-Spalte, BPM/Tonart/Laenge
in der Liste (nach dem ersten Laden) und eine Animation beim Anstecken des Controllers.

## Audio
Der Ton geht ueber den PC (Standard-Ausgabe), nicht ueber die Soundkarte des FLX6.
Unter Einstellungen > Audio-Ausgabe kann man das Geraet wechseln. Vorhoeren braucht eine Ausgabe mit 4 Kanaelen.

## Controller
- Wird automatisch erkannt (Name enthaelt "DDJ"). rekordbox/Serato/Mixxx vorher schliessen.
- DDJ-FLX6: MIDI-Werte aus https://github.com/jrasko/DDJ-FLX6-Mixxx-mapping
- DDJ-200: MIDI-Werte aus dem Mixxx-Mapping. Liste scrollen: Shift + Jogwheel. Laden: Shift + Kopfhoerer.
- Falsche Taste? Aktion und Deck waehlen, "MIDI lernen", Taste bewegen.

## Bedienung
- **Scroll-Knopf:** drehen = Liste scrollen, druecken = zwischen Titel und Samples wechseln.
  LOAD laedt den markierten Eintrag auf das Deck (nur wenn das Deck steht).
- **AUTO SYNC:** alle Decks folgen Tempo und Beat des Master-Decks. Der Tempo-Regler wirkt dann nur am Master.
- **Merge FX:** Auswahl-Knopf = ECHO / REVERB / ROLL / NOISE, Regler druecken = an/aus, drehen = Staerke.
  Oben "FX aus: Titel ENDET / laeuft WEITER" legt fest, was beim zweiten Druecken passiert.
  Shift + Druecken laesst den Titel immer weiterlaufen.
- **Samples:** "Sample-Ordner" waehlen, die ersten 16 (max. 60 s) liegen auf den Pads (FLX6: SAMPLER-Modus).
  Klick = Start, Shift+Klick = Stopp, Sample auf ein Pad ziehen = neu belegen.
- **Tonart:** steht im Deck, z.B. "Am 8A" (Camelot). Ist eine Schaetzung und gilt fuer das Originaltempo.

## Tasten am DDJ-FLX6
- **HOT CUE:** Pad setzt/springt, Shift+Pad loescht. Bei SYNC bleibt das Deck nach dem Sprung im Takt.
- **PAD FX (halten):** 1 Roll 1/2, 2 Roll 1/4, 3 Roll 1/8, 4 Trans, 5 Echo, 6 Reverb, 7 Flanger, 8 Brake.
- **BEAT JUMP:** -1 +1 -2 +2 -4 +4 -8 +8 Beats.
- **BEAT LOOP (Shift+BEAT JUMP):** 1/4 bis 32 Beats.
- **IN / OUT:** Loop setzen; IN lang halten = 4-Beat-Loop. **RELOOP/EXIT:** raus bzw. letzten Loop wieder.
- **CUE/LOOP CALL:** Loop halbieren / verdoppeln.
- **Beat FX (FX1 und FX2):** FX SELECT waehlt Echo, Reverb, Roll, Noise, Trans, Flanger, Delay, Ping Pong,
  Phaser, Crush; CH SELECT das Ziel; BEAT 1/4 bis 32; LEVEL/DEPTH die Staerke; ON/OFF an/aus.
- **Release FX (Shift+ON/OFF halten):** Bremse wie beim Plattenspieler.
- **TAP/AUTO:** Knopf TAP im Programm (Shift+Klick = AUTO) oder per "MIDI lernen" auf eine Taste legen.
- Nicht belegt: Keyboard, Key Shift, Sp. Scratch, Memory, Jog Cutter.

## Fehlt noch
Keylock (Tempo aendert auch die Tonhoehe), Stems, Aufnahme, Speichern der Hotcues.

## Lizenz
Nutzt JUCE (AGPLv3). Wenn du das Programm weitergibst, muss der Quellcode unter AGPLv3 offen sein.
