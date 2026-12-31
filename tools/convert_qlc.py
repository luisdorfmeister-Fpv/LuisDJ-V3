#!/usr/bin/env python3
"""Wandelt die QLC+-Lampenbibliothek (*.qxf, Apache 2.0) in assets/fixtures.gz um.
Aufruf: convert_qlc.py <qlcplus/resources/fixtures> <assets/fixtures.gz>"""
import gzip, pathlib, re, sys
import xml.etree.ElementTree as ET

NS = "{http://www.qlcplus.org/FixtureDefinition}"
COLOUR = {"Red": "R", "Green": "G", "Blue": "B", "White": "W", "Amber": "A"}
NAMES = {"white": "ffffff", "open": "ffffff", "red": "ff0000", "orange": "ff8000", "yellow": "ffee00", "green": "00ff00",
         "cyan": "00ffee", "turquoise": "00ffee", "light blue": "60c0ff", "blue": "0030ff", "magenta": "ff00ff",
         "purple": "8000ff", "violet": "8000ff", "pink": "ff00a0"}

def caps(ch):
    for c in ch.findall(NS + "Capability"):
        yield int(c.get("Min", 0)), int(c.get("Max", 0)), c.get("Preset", ""), (c.text or "").strip(), c

def mid(lo, hi):
    return (lo + hi) // 2

def wheel(ch):
    result, seen = [], set()
    for lo, hi, preset, text, c in caps(ch):
        low = text.lower()
        if preset == "ColorDoubleMacro" or "/" in low or "+" in low or re.search(r"rotat|scroll|rainbow|split|random", low):
            continue
        colour = (c.get("Res1") or c.get("Color") or "").lstrip("#").lower()
        if not re.fullmatch(r"[0-9a-f]{6}", colour):
            colour = next((v for k, v in sorted(NAMES.items(), key=lambda x: -len(x[0])) if re.search(r"\b" + k + r"\b", low)), None)
        if colour and colour not in seen and len(result) < 16:
            seen.add(colour)
            result.append(f"{colour}:{mid(lo, hi)}")
    return "C(" + ";".join(result) + ")" if result else "0"

def gobos(ch):
    opened, others = None, []
    for lo, hi, preset, text, c in caps(ch):
        low = text.lower()
        if re.search(r"shak|rotat|scroll|rainbow|random|effect|flow", low) or preset == "GoboShakeMacro":
            continue
        if opened is None and (re.search(r"\bopen\b|no gobo|white", low) or preset == "NoFunction"):
            opened = mid(lo, hi)
        elif preset == "GoboMacro" or "gobo" in low:
            others.append(mid(lo, hi))
    values = [opened if opened is not None else 0] + others[:11]
    return "O(" + ";".join(map(str, values)) + ")"

def shutter(ch):
    for lo, hi, preset, text, c in caps(ch):
        if preset == "ShutterOpen" or re.search(r"\b(open|no strobe|strobe off|no function)\b", text.lower()):
            return f"={mid(lo, hi)}"
    return "0"

def convert(ch):
    preset = ch.get("Preset", "")
    name = ch.get("Name", "").lower()
    group_el = ch.find(NS + "Group")
    group = (group_el.text or "") if group_el is not None else ""
    fine = group_el is not None and group_el.get("Byte") == "1"
    colour_el = ch.find(NS + "Colour")
    colour = (colour_el.text or "") if colour_el is not None else ""
    if preset.startswith("Position"):
        axis = "T" if "Tilt" in preset else "P" if "Pan" in preset else None
        return "0" if axis is None else axis.lower() if preset.endswith("Fine") else axis
    if preset.startswith("Intensity"):
        if preset.endswith("Fine"):
            return "0"
        kind = preset[len("Intensity"):]
        if kind in ("Dimmer", "MasterDimmer"):
            return "D"
        return COLOUR.get(kind, "0")
    if preset.startswith("Shutter"):
        return shutter(ch)
    if preset.startswith("ColorWheel") or preset == "ColorMacro":
        return wheel(ch)
    if preset.startswith("Gobo"):
        return "0" if "Index" in preset or "Fine" in preset else gobos(ch)
    if preset:
        return "0"
    if group == "Pan":
        return "p" if fine else "P"
    if group == "Tilt":
        return "t" if fine else "T"
    if fine:
        return "0"
    if group == "Intensity":
        if colour in COLOUR:
            return COLOUR[colour]
        if colour or re.search(r"cyan|magenta|yellow|uv|lime|hue|saturation|strobe|speed", name):
            return "0"
        return "D"
    if group == "Shutter":
        return shutter(ch)
    if group == "Colour":
        return "0" if re.search(r"cto|ctb|temperature|speed|macro|rotat", name) else wheel(ch)
    if group == "Gobo":
        return "0" if re.search(r"rotat|index|shake|speed", name) else gobos(ch)
    return "0"

def clean(text):
    return re.sub(r"[\t\r\n]+", " ", text or "").strip()

def main(source, target):
    lines, files, failed = [], 0, 0
    for path in sorted(pathlib.Path(source).rglob("*.qxf")):
        try:
            root = ET.parse(path).getroot()
            maker, model, kind = (clean(root.findtext(NS + t)) for t in ("Manufacturer", "Model", "Type"))
            channels = {c.get("Name"): convert(c) for c in root.findall(NS + "Channel")}
            files += 1
            for mode in root.findall(NS + "Mode"):
                order = sorted(mode.findall(NS + "Channel"), key=lambda c: int(c.get("Number", 0)))
                tokens = [channels.get(c.text, "0") for c in order]
                if 0 < len(tokens) <= 128 and any(t != "0" for t in tokens):
                    spec = ",".join(tokens) if len(tokens) > 1 else tokens[0] + ","
                    lines.append("\t".join((maker, model, kind, clean(mode.get("Name")), spec)))
        except (ET.ParseError, ValueError):
            failed += 1
    lines.sort(key=str.lower)
    with open(target, "wb") as out:
        out.write(gzip.compress("\n".join(lines).encode("utf-8"), 9, mtime=0))
    print(f"{files} Lampen, {len(lines)} Modi, {failed} Fehler")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
