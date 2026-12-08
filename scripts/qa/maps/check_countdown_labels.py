#!/usr/bin/env python3
"""Check that every superweapon countdown a player of a map can get has its label in every language of the game data.

    check_countdown_labels.py <Zero Hour data> [<map.endmap>] [<more .big files with strings>...]

The countdowns at the top right of the screen (InGameUI) are shown for special powers with "PublicTimer = Yes" and read
as "<GUI:power name>: 0:15"; a label missing from the strings shows as "MISSING: 'GUI:...'" (the owner's playtest of
08/12/2026, Straight to Hormuz, Russian data: "MISSING: 'GUI:SpecialAbilityRangerCaptureBuilding'"; that capture has
"PublicTimer = No" and got its countdown by an engine bug, see InGameUI::objectChangedTeam).

The powers a player can get: those of an object some command set's button builds (DOZER_CONSTRUCT, UNIT_BUILD, ...),
from the game's INI (the .big files of <Zero Hour data>) and the map's own INI (map_ini of the END map file). EA's cut
objects no button builds (SupW_AmericaCruiseMissileLauncher, Lazr_AmericaLaserCannon: their powers have no label in any
language) are not counted. The languages: each generals.csf found in the .big files of <Zero Hour data> and in the
extra .big files (the Russian 00RussianZH.big, for one); the map's own strings count for every language.

Prints one line per language and power checked, then "countdown_labels languages=N powers=M missing=K"; exit code 1
when a label is missing (or nothing was found to check), 0 otherwise. Reads only.
"""
import os
import re
import sqlite3
import struct
import sys


def big_entries(path):
    """(name, bytes) of each file of a .big archive."""
    with open(path, "rb") as file:
        data = file.read()
    if data[:4] not in (b"BIGF", b"BIG4"):
        return
    count = struct.unpack(">I", data[8:12])[0]
    offset = 16
    for _ in range(count):
        start, size = struct.unpack(">II", data[offset:offset + 8])
        end = data.index(b"\0", offset + 8)
        name = data[offset + 8:end].decode("latin-1").replace("\\", "/")
        offset = end + 1
        yield name, data[start:start + size]


def csf_labels(data):
    """The labels (lower case) of a generals.csf."""
    if data[:4] != b" FSC":
        return set()
    label_count = struct.unpack("<I", data[8:12])[0]
    offset = 24
    labels = set()
    for _ in range(label_count):
        if data[offset:offset + 4] != b" LBL":
            break
        string_count, length = struct.unpack("<II", data[offset + 4:offset + 12])
        offset += 12
        labels.add(data[offset:offset + length].decode("latin-1").lower())
        offset += length
        for _ in range(string_count):
            tag = data[offset:offset + 4]
            characters = struct.unpack("<I", data[offset + 4:offset + 8])[0]
            offset += 8 + characters * 2
            if tag == b"WRTS":
                offset += 4 + struct.unpack("<I", data[offset:offset + 4])[0]
    return labels


def blocks(text):
    """(kind, name, extra, body lines) of each top-level INI block, comments removed. A top-level block starts at a line
    that is not indented ("Object AmericaInfantryRanger") and runs to the next such line other than "End" (the nested
    blocks, modules and fields of EA's INI files are indented)."""
    kinds = ("Object", "ChildObject", "ObjectReskin", "SpecialPower", "CommandButton", "CommandSet")
    current = None
    for raw in text.splitlines():
        line = raw.split(";")[0].split("//")[0].rstrip()
        if not line.strip():
            continue
        words = line.split()
        if not raw[:1].isspace() and words[0].lower() != "end":
            if current is not None:
                yield current
            current = (words[0], words[1], words[2] if len(words) > 2 else "", []) \
                if words[0] in kinds and len(words) >= 2 else None
        elif current is not None:
            current[3].append(line.strip())
    if current is not None:
        yield current


def main():
    if len(sys.argv) < 2:
        print(__doc__, file=sys.stderr)
        return 2
    data_folder = sys.argv[1]
    map_file = sys.argv[2] if len(sys.argv) > 2 and sys.argv[2].endswith(".endmap") else None
    extra = [path for path in sys.argv[2:] if path.endswith(".big")]

    big_files = sorted(os.path.join(root, name) for root, _, names in os.walk(data_folder) for name in names
                       if name.lower().endswith(".big"))
    ini_texts = []
    languages = {}
    for path in big_files + extra:
        for name, data in big_entries(path):
            lower = name.lower()
            if lower.startswith("data/ini/") and lower.endswith(".ini") and "/default/" not in lower:
                ini_texts.append(data.decode("latin-1"))
            elif lower.endswith("/generals.csf"):
                labels = csf_labels(data)
                if labels:
                    languages["%s:%s" % (os.path.basename(path), name)] = labels
    map_strings = set()
    if map_file:
        database = sqlite3.connect("file:" + map_file + "?mode=ro", uri=True)
        map_strings = {label.lower() for (label,) in database.execute("select label from map_strings")}
        ini_texts += [bytes(text).decode("latin-1") for (text,) in database.execute("select text from map_ini")]

    public_timer = set()
    object_powers = {}
    parents = {}
    button_objects = {}
    used_buttons = set()
    for text in ini_texts:
        for kind, name, extra_word, body in blocks(text):
            if kind == "SpecialPower":
                if any(re.match(r"PublicTimer\s*=\s*Yes\b", line, re.IGNORECASE) for line in body):
                    public_timer.add(name)
                else:
                    public_timer.discard(name)
            elif kind in ("Object", "ChildObject", "ObjectReskin"):
                powers = object_powers.setdefault(name, set())
                for line in body:
                    match = re.match(r"SpecialPowerTemplate\s*=\s*(\S+)", line)
                    if match:
                        powers.add(match.group(1))
                if kind != "Object" and extra_word:
                    parents[name] = extra_word
            elif kind == "CommandButton":
                for line in body:
                    match = re.match(r"Object\s*=\s*(\S+)", line)
                    if match:
                        button_objects[name] = match.group(1)
            elif kind == "CommandSet":
                for line in body:
                    match = re.match(r"\d+\s*=\s*(\S+)", line)
                    if match:
                        used_buttons.add(match.group(1))

    def powers_of(name, seen=()):
        found = set(object_powers.get(name, ()))
        if name in parents and name not in seen:
            found |= powers_of(parents[name], seen + (name,))
        return found

    built = {button_objects[button] for button in used_buttons if button in button_objects}
    powers = sorted({power for name in built for power in powers_of(name) if power in public_timer})
    missing = 0
    for language, labels in sorted(languages.items()):
        for power in powers:
            label = "gui:" + power.lower()
            found = label in labels or label in map_strings
            missing += 0 if found else 1
            print("countdown_label language=%s power=%s label=GUI:%s found=%s" % (language, power, power,
                                                                                   "yes" if found else "no"))
    print("countdown_labels languages=%d powers=%d missing=%d" % (len(languages), len(powers), missing))
    return 1 if missing or not languages or not powers else 0


if __name__ == "__main__":
    sys.exit(main())
