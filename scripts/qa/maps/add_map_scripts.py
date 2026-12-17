#!/usr/bin/env python3
"""Add scripts (and areas) to a Zero Hour map, for headless tests of script actions and END triggers.

    add_map_scripts.py <in.map> <out.map> <scripts.json>
    add_map_scripts.py --extract <archive.big> <path in the archive> <out file>
    add_map_scripts.py --scb <spec.json> <out.scb>

The scripts are appended to the script list of the map's civilian player (the side whose
playerFaction is FactionCivilian, usually PlyrCivilian): in a skirmish or multiplayer game that
is the only map side whose scripts run as they are (SidesList::prepareForMP_or_Skirmish keeps
it; the other sides' scripts become the AI players' templates). Without one, the first side
(neutral) gets them. The map is written uncompressed; the engine reads both. scripts.json is
a list of scripts:

    [{"name": "Setup", "oneShot": true, "active": true,
      "conditions": [[{"type": "CONDITION_TRUE"}]],            # OR of ANDs
      "actions": [{"type": "OIL_DERRICK_SET_INCOME",
                   "params": [["OBJECT_TYPE", "TechOilDerrick"], ["INT", 300]]}]}]

Condition, action and parameter types are the names of the enums in
GeneralsMD/Code/GameEngine/Include/GameLogic/Scripts.h; the numbers are read from there,
and the engine also matches actions and conditions by name (ScriptAction::ParseAction).
A parameter value is an int, a real, a string, or [x, y, z] for COORD3D.

scripts.json may instead be an object {"scripts": [...], "areas": [...], "teams": [...], "sideGroups": [...]}: the
scripts as above; "teams" are team dicts appended to the SidesList's teams (keys as the engine's teamName, teamOwner,
teamUnitType1 ...: a Python int is written as an int, a float as a real, a bool as a bool, text as text); "sideGroups"
are script groups {"side": <playerName>, "group": <name>, "subroutine": bool, "scripts": [...]} appended to that side's
script list (a skirmish side's group named "[END additions] ..." adds to the stock skirmish scripts,
Core/GameEngine/Include/GameLogic/SkirmishScriptAdditions.h);
and areas appended to the map's polygon triggers (the areas of END triggers' area("Name"), EA's
trigger areas), each {"name": "Strait", "points": [[x, y], ...]} in world coordinates (whole
numbers, at least 3 points; not a water area). Layout: GameLogic/Map/PolygonTrigger.cpp
(PolygonTrigger::ParsePolygonTriggersDataChunk).
"objects" are map objects appended to the ObjectsList (WorldHeightMap::ParseObjectData): {"type": <template>, "x", "y",
"z" (default 0), "angle" (radians, default 0), "properties": {...} (the object's Dict, typed as for "teams"), "first": true
to put it before the map's own objects instead (the game makes them in this order, the first gets ObjectID 1)};
"waypoints" are {"name", "x", "y"}: objects "*Waypoints/Waypoint" with the next free waypointID and that waypointName
(the camera actions of scripts take waypoints); "timeOfDay" (1 morning, 2 afternoon, 3 evening, 4 night) sets the
map's GlobalLighting time of day, the lighting the game starts with.
With --scb the spec's "teams" and "sideGroups" are written as a script file instead (.scb, the file WorldBuilder's
Script dialog exports and imports, ScriptDialog.cpp): a PlayerScriptsList with one ScriptList per side named in
sideGroups (in order of first mention), ScriptsPlayers (version 2, no side dictionaries: those names), the empty
ObjectsList, PolygonTriggers and WaypointsList WorldBuilder writes, and ScriptTeams (the team dicts). The END Editor's
agent command scripts.import adds such a file to the open map.
Layout: Common/System/DataChunk.cpp, GameLogic/Map/SidesList.cpp (the PlayerScriptsList
chunk is the last part of the SidesList chunk) and GameLogic/ScriptEngine/Scripts.cpp
(Script, OrCondition, Condition, ScriptAction, Parameter::WriteParameter).
"""
import json
import os
import re
import struct
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
SCRIPTS_H = os.path.join(REPO, "GeneralsMD", "Code", "GameEngine", "Include", "GameLogic", "Scripts.h")

DICT_ASCIISTRING = 3
K_SCRIPT_DATA_VERSION_2 = 2
K_SCRIPT_OR_CONDITION_DATA_VERSION_1 = 1
K_SCRIPT_CONDITION_VERSION_4 = 4
K_SCRIPT_ACTION_VERSION_2 = 2


def read_enum(text, start):
    """The values of the C enum that begins with `start`, up to its NUM_ITEMS."""
    body = text[text.index(start):]
    body = body[body.index("{") + 1:]
    body = re.sub(r"//[^\n]*|/\*.*?\*/", "", body, flags=re.S)
    values, value = {}, 0
    for item in body.split(","):
        item = item.strip()
        if not item:
            continue
        name, _, explicit = item.partition("=")
        name = name.strip()
        if explicit.strip():
            value = int(explicit.strip(), 0)
        if name == "NUM_ITEMS" or name.startswith("NUM_ITEMS"):
            break
        values[name] = value
        value += 1
    return values


def enums():
    text = open(SCRIPTS_H, encoding="latin1").read()
    return (read_enum(text, "enum ScriptActionType"), read_enum(text, "enum ConditionType"),
            read_enum(text, "enum ParameterType"))


def refpack_decode(s):
    """Decompress a RefPack stream (Editor/core/src/compression.cpp decodeRefPack)."""
    kind = (s[0] << 8) | s[1]
    if (kind & 0xFF) != 0xFB:
        raise ValueError("not a RefPack stream")
    i = 2
    width = 4 if kind & 0x8000 else 3
    if kind & 0x100:
        i += width
    size = int.from_bytes(s[i:i + width], "big")
    i += width
    out = bytearray()

    def emit(count, distance, run):
        nonlocal i
        out.extend(s[i:i + count])
        i += count
        for _ in range(run):
            out.append(out[-distance])

    while True:
        a = s[i]
        i += 1
        if not a & 0x80:
            b = s[i]
            i += 1
            emit(a & 3, (((a & 0x60) << 3) | b) + 1, ((a & 0x1C) >> 2) + 3)
        elif not a & 0x40:
            b, c = s[i], s[i + 1]
            i += 2
            emit(b >> 6, (((b & 0x3F) << 8) | c) + 1, (a & 0x3F) + 4)
        elif not a & 0x20:
            b, c, d = s[i], s[i + 1], s[i + 2]
            i += 3
            emit(a & 3, ((((a & 0x10) >> 4) << 16) | (b << 8) | c) + 1, (((a & 0x0C) >> 2) << 8) + d + 5)
        else:
            literals = ((a & 0x1F) << 2) + 4
            if literals <= 112:
                emit(literals, 0, 0)
            else:
                emit(a & 3, 0, 0)
                break
    if len(out) != size:
        raise ValueError("RefPack: %d of %d bytes" % (len(out), size))
    return bytes(out)


def load_map(path):
    data = open(path, "rb").read()
    if data[:4] == b"EAR\0":
        data = refpack_decode(data[8:])
    if data[:4] != b"CkMp":
        raise ValueError("%s: not a chunky map" % path)
    return data


class Chunky:
    """A chunk file: its name table and the bytes after it."""

    def __init__(self, data):
        count, = struct.unpack_from("<i", data, 4)
        pos = 8
        self.ids = {}
        for _ in range(count):
            length = data[pos]
            name = data[pos + 1:pos + 1 + length].decode("latin1")
            pos += 1 + length
            ident, = struct.unpack_from("<I", data, pos)
            pos += 4
            self.ids[name] = ident
        self.body = bytearray(data[pos:])

    def id(self, name):
        if name not in self.ids:
            self.ids[name] = max(self.ids.values(), default=0) + 1
        return self.ids[name]

    def find(self, name, start, end):
        """(header offset, data offset, data end) of the first `name` chunk in body[start:end]."""
        ident = self.ids.get(name)
        pos = start
        while pos + 10 <= end:
            cid, _, size = struct.unpack_from("<IHI", self.body, pos)
            if cid == ident:
                return pos, pos + 10, pos + 10 + size
            pos += 10 + size
        raise ValueError("no %s chunk" % name)

    def resize(self, header, delta):
        cid, version, size = struct.unpack_from("<IHI", self.body, header)
        struct.pack_into("<IHI", self.body, header, cid, version, size + delta)

    def serialize(self):
        out = bytearray(b"CkMp")
        out += struct.pack("<i", len(self.ids))
        for name, ident in self.ids.items():
            raw = name.encode("latin1")
            out += bytes([len(raw)]) + raw + struct.pack("<I", ident)
        return bytes(out + self.body)


class Writer:
    def __init__(self, chunky):
        self.chunky = chunky
        self.data = bytearray()
        self.open_chunks = []

    def open(self, name, version):
        self.data += struct.pack("<IHI", self.chunky.id(name), version, 0)
        self.open_chunks.append(len(self.data))

    def close(self):
        start = self.open_chunks.pop()
        struct.pack_into("<I", self.data, start - 4, len(self.data) - start)

    def int(self, v):
        self.data += struct.pack("<i", v)

    def real(self, v):
        self.data += struct.pack("<f", v)

    def byte(self, v):
        self.data += struct.pack("<B", v)

    def ascii(self, text):
        raw = text.encode("latin1")
        self.data += struct.pack("<H", len(raw)) + raw

    def name_key(self, name):
        self.int((self.chunky.id(name) << 8) | DICT_ASCIISTRING)


def write_parameter(w, param_types, param):
    kind, value = param
    w.int(param_types[kind])
    if kind == "COORD3D":
        for v in value:
            w.real(float(v))
        return
    w.int(int(value) if isinstance(value, (bool, int)) else 0)
    w.real(float(value) if isinstance(value, float) else 0.0)
    w.ascii(value if isinstance(value, str) else "")


def write_script(w, script, actions, conditions, param_types):
    w.open("Script", K_SCRIPT_DATA_VERSION_2)
    w.ascii(script["name"])
    w.ascii(script.get("comment", ""))
    w.ascii("")
    w.ascii("")
    w.byte(1 if script.get("active", True) else 0)
    w.byte(1 if script.get("oneShot", False) else 0)
    for _ in range(3):  # easy, normal, hard
        w.byte(1)
    w.byte(1 if script.get("subroutine", False) else 0)  # subroutine
    w.int(script.get("delaySeconds", 0))
    for ands in script.get("conditions", [[{"type": "CONDITION_TRUE"}]]):
        w.open("OrCondition", K_SCRIPT_OR_CONDITION_DATA_VERSION_1)
        for cond in ands:
            w.open("Condition", K_SCRIPT_CONDITION_VERSION_4)
            w.int(conditions[cond["type"]])
            w.name_key(cond["type"])
            params = cond.get("params", [])
            w.int(len(params))
            for p in params:
                write_parameter(w, param_types, p)
            w.close()
        w.close()
    for action in script.get("actions", []):
        w.open("ScriptAction", K_SCRIPT_ACTION_VERSION_2)
        w.int(actions[action["type"]])
        w.name_key(action["type"])
        params = action.get("params", [])
        w.int(len(params))
        for p in params:
            write_parameter(w, param_types, p)
        w.close()
    w.close()


def read_dict(chunky, body, pos, names):
    """A Dict at body[pos:] (DataChunkInput::readDict): ({key: value}, position after it)."""
    count, = struct.unpack_from("<H", body, pos)
    pos += 2
    values = {}
    for _ in range(count):
        key_and_type, = struct.unpack_from("<i", body, pos)
        pos += 4
        kind, key = key_and_type & 0xFF, names.get(key_and_type >> 8, "")
        if kind == 0:
            values[key], pos = body[pos], pos + 1
        elif kind in (1, 2):
            values[key], = struct.unpack_from("<i" if kind == 1 else "<f", body, pos)
            pos += 4
        elif kind in (3, 4):
            length, = struct.unpack_from("<H", body, pos)
            width = 1 if kind == 3 else 2
            raw = bytes(body[pos + 2:pos + 2 + length * width])
            values[key] = raw.decode("latin1" if kind == 3 else "utf-16-le")
            pos += 2 + length * width
        else:
            raise ValueError("bad Dict entry type %d" % kind)
    return values, pos


def civilian_side(chunky, sides_header, sides_data):
    """The index of the FactionCivilian side in the SidesList chunk (SidesList::ParseSidesDataChunk), or 0."""
    body = chunky.body
    version, = struct.unpack_from("<H", body, sides_header + 4)
    names = {v: k for k, v in chunky.ids.items()}
    count, = struct.unpack_from("<i", body, sides_data)
    pos = sides_data + 4
    for index in range(count):
        side, pos = read_dict(chunky, body, pos, names)
        if side.get("playerFaction") == "FactionCivilian":
            return index
        builds, = struct.unpack_from("<i", body, pos)
        pos += 4
        for _ in range(builds):
            for _ in range(2):  # building name, template name
                length, = struct.unpack_from("<H", body, pos)
                pos += 2 + length
            pos += 4 * 4 + 1 + 4  # location, angle, initially built, rebuilds
            if version >= 3:
                length, = struct.unpack_from("<H", body, pos)
                pos += 2 + length + 4 + 3  # script, health, whiner, unsellable, repairable
    return 0


def sides_layout(chunky, sides_data):
    """The SidesList's sides: [(player name, faction)] in order, and the offset of the teams' count after them."""
    body = chunky.body
    sides_header = sides_data - 10
    version, = struct.unpack_from("<H", body, sides_header + 4)
    names = {v: k for k, v in chunky.ids.items()}
    count, = struct.unpack_from("<i", body, sides_data)
    pos = sides_data + 4
    sides = []
    for _ in range(count):
        side, pos = read_dict(chunky, body, pos, names)
        sides.append((side.get("playerName", ""), side.get("playerFaction", "")))
        builds, = struct.unpack_from("<i", body, pos)
        pos += 4
        for _ in range(builds):
            for _ in range(2):
                length, = struct.unpack_from("<H", body, pos)
                pos += 2 + length
            pos += 4 * 4 + 1 + 4
            if version >= 3:
                length, = struct.unpack_from("<H", body, pos)
                pos += 2 + length + 4 + 3
    return sides, pos


def write_dict(w, values):
    """A Dict (DataChunkOutput::writeDict): bool, int, real or ascii values by their Python type."""
    w.data += struct.pack("<H", len(values))
    for key, value in values.items():
        if isinstance(value, bool):
            w.int((w.chunky.id(key) << 8) | 0)
            w.byte(1 if value else 0)
        elif isinstance(value, int):
            w.int((w.chunky.id(key) << 8) | 1)
            w.int(value)
        elif isinstance(value, float):
            w.int((w.chunky.id(key) << 8) | 2)
            w.real(value)
        else:
            w.int((w.chunky.id(key) << 8) | 3)
            w.ascii(value)


def player_scripts_list(chunky):
    """(SidesList header, data, end, PlayerScriptsList header) of the map."""
    body = chunky.body
    sides, sides_data, sides_end = chunky.find("SidesList", 0, len(body))
    ident = chunky.ids["PlayerScriptsList"]
    for pos in range(sides_data, sides_end - 9):
        cid, _, size = struct.unpack_from("<IHI", body, pos)
        if cid == ident and pos + 10 + size == sides_end:
            return sides, sides_data, sides_end, pos
    raise ValueError("no PlayerScriptsList in the SidesList")


def add_teams(chunky, teams):
    """Append team dicts to the SidesList's teams (SidesList::ParseSidesDataChunk, version 2 and later)."""
    if not teams:
        return
    sides, sides_data, sides_end, psl = player_scripts_list(chunky)
    _, teams_pos = sides_layout(chunky, sides_data)
    count, = struct.unpack_from("<i", chunky.body, teams_pos)
    w = Writer(chunky)
    for team in teams:
        write_dict(w, team)
    chunky.body[psl:psl] = w.data  # the teams end where the PlayerScriptsList begins
    struct.pack_into("<i", chunky.body, teams_pos, count + len(teams))
    chunky.resize(sides, len(w.data))


def add_side_groups(chunky, side_groups, actions, conditions, param_types):
    """Append script groups to the script lists of named sides: [{"side", "group", "subroutine", "scripts"}]."""
    for entry in side_groups:
        sides_header, sides_data, sides_end, psl = player_scripts_list(chunky)
        sides, _ = sides_layout(chunky, sides_data)
        index = [name for name, _ in sides].index(entry["side"])
        list_header, list_data, list_end = None, psl + 10, psl + 10
        for _ in range(index + 1):
            list_header, list_data, list_end = chunky.find("ScriptList", list_end, sides_end)
        w = Writer(chunky)
        w.open("ScriptGroup", 2)
        w.ascii(entry["group"])
        w.byte(1)  # active
        w.byte(1 if entry.get("subroutine", False) else 0)
        for script in entry["scripts"]:
            write_script(w, script, actions, conditions, param_types)
        w.close()
        chunky.body[list_end:list_end] = w.data
        for header in (list_header, psl, sides_header):
            chunky.resize(header, len(w.data))


def add_areas(chunky, areas):
    """Append polygon triggers to the PolygonTriggers chunk (version 3 or 4) of the map."""
    body = chunky.body
    header, data, end = chunky.find("PolygonTriggers", 0, len(body))
    version, = struct.unpack_from("<H", body, header + 4)
    count, = struct.unpack_from("<i", body, data)
    pos, max_id = data + 4, 0
    for _ in range(count):  # the highest trigger id of the map's own areas
        for _ in range(2 if version >= 4 else 1):  # name, layer name
            length, = struct.unpack_from("<H", body, pos)
            pos += 2 + length
        trigger_id, = struct.unpack_from("<i", body, pos)
        max_id = max(max_id, trigger_id)
        pos += 4 + (1 if version >= 2 else 0) + (5 if version >= 3 else 0)
        points, = struct.unpack_from("<i", body, pos)
        pos += 4 + 12 * points
    if pos != end or version < 3:
        raise ValueError("unexpected PolygonTriggers chunk (version %d)" % version)
    w = Writer(chunky)
    for area in areas:
        if len(area["points"]) < 3:
            raise ValueError("area %s needs at least 3 points" % area["name"])
        max_id += 1
        w.ascii(area["name"])
        if version >= 4:
            w.ascii("")  # layer name
        w.int(max_id)
        w.byte(0)  # not a water area
        w.byte(0)  # not a river
        w.int(0)  # river start
        w.int(len(area["points"]))
        for x, y in area["points"]:
            w.int(int(x))
            w.int(int(y))
            w.int(0)
    body[end:end] = w.data
    struct.pack_into("<i", body, data, count + len(areas))
    chunky.resize(header, len(w.data))


def add_objects(chunky, objects, waypoints):
    """Append Object chunks (version 3: position, angle, flags, template name, Dict) to the map's ObjectsList."""
    if not objects and not waypoints:
        return
    body = chunky.body
    header, data, end = chunky.find("ObjectsList", 0, len(body))
    names = {v: k for k, v in chunky.ids.items()}
    object_id = chunky.ids.get("Object")
    pos, max_waypoint = data, 0
    while pos + 10 <= end:
        cid, _, size = struct.unpack_from("<IHI", body, pos)
        if cid == object_id:
            p = pos + 10 + 20
            length, = struct.unpack_from("<H", body, p)
            properties, _ = read_dict(chunky, body, p + 2 + length, names)
            if isinstance(properties.get("waypointID"), int):
                max_waypoint = max(max_waypoint, properties["waypointID"])
        pos += 10 + size
    entries = list(objects)
    for waypoint in waypoints:
        max_waypoint += 1
        entries.append({"type": "*Waypoints/Waypoint", "x": waypoint["x"], "y": waypoint["y"],
                        "properties": {"waypointID": max_waypoint, "waypointName": waypoint["name"]}})
    first = Writer(chunky)
    last = Writer(chunky)
    for entry in entries:
        w = first if entry.get("first") else last
        w.open("Object", 3)
        w.real(float(entry["x"]))
        w.real(float(entry["y"]))
        w.real(float(entry.get("z", 0.0)))
        w.real(float(entry.get("angle", 0.0)))
        w.int(int(entry.get("flags", 0)))
        w.ascii(entry["type"])
        write_dict(w, entry.get("properties", {}))
        w.close()
    body[end:end] = last.data
    body[data:data] = first.data
    chunky.resize(header, len(first.data) + len(last.data))


def set_time_of_day(chunky, time_of_day):
    """The first field of the GlobalLighting chunk: the time of day the map starts with (TimeOfDay, 1..4)."""
    if time_of_day is None:
        return
    if not 1 <= int(time_of_day) <= 4:
        raise ValueError("timeOfDay must be 1..4")
    header, data, end = chunky.find("GlobalLighting", 0, len(chunky.body))
    struct.pack_into("<i", chunky.body, data, int(time_of_day))


def add_scripts(in_map, out_map, spec):
    actions, conditions, param_types = enums()
    chunky = Chunky(load_map(in_map))
    if isinstance(spec, dict):
        add_areas(chunky, spec.get("areas", []))
        add_teams(chunky, spec.get("teams", []))
        add_side_groups(chunky, spec.get("sideGroups", []), actions, conditions, param_types)
        add_objects(chunky, spec.get("objects", []), spec.get("waypoints", []))
        set_time_of_day(chunky, spec.get("timeOfDay"))
        spec = spec.get("scripts", [])
    body = chunky.body
    sides, sides_data, sides_end = chunky.find("SidesList", 0, len(body))
    # PlayerScriptsList ends the SidesList chunk: find the header whose chunk ends exactly there.
    ident = chunky.ids["PlayerScriptsList"]
    psl = None
    for pos in range(sides_data, sides_end - 9):
        cid, _, size = struct.unpack_from("<IHI", body, pos)
        if cid == ident and pos + 10 + size == sides_end:
            psl = pos
            break
    if psl is None:
        raise ValueError("no PlayerScriptsList in the SidesList")
    target = civilian_side(chunky, sides, sides_data)
    script_list, list_data, list_end = None, psl + 10, psl + 10
    for _ in range(target + 1):
        script_list, list_data, list_end = chunky.find("ScriptList", list_end, sides_end)
    w = Writer(chunky)
    for script in spec:
        write_script(w, script, actions, conditions, param_types)
    body[list_end:list_end] = w.data
    for header in (script_list, psl, sides):
        chunky.resize(header, len(w.data))
    open(out_map, "wb").write(chunky.serialize())


def write_scb(spec, out_scb):
    """The spec's teams and side groups as a WorldBuilder script file (ScriptDialog::OnSave's layout)."""
    actions, conditions, param_types = enums()
    chunky = Chunky(b"CkMp" + struct.pack("<i", 0))
    sides = []
    for entry in spec.get("sideGroups", []):
        if entry["side"] not in sides:
            sides.append(entry["side"])
    w = Writer(chunky)
    w.open("PlayerScriptsList", 1)  # K_SCRIPTS_DATA_VERSION_1
    for side in sides:
        w.open("ScriptList", 1)  # K_SCRIPT_LIST_DATA_VERSION_1
        for entry in spec["sideGroups"]:
            if entry["side"] != side:
                continue
            w.open("ScriptGroup", 2)  # K_SCRIPT_GROUP_DATA_VERSION_2
            w.ascii(entry["group"])
            w.byte(1)  # active
            w.byte(1 if entry.get("subroutine", False) else 0)
            for script in entry["scripts"]:
                write_script(w, script, actions, conditions, param_types)
            w.close()
        w.close()
    w.close()
    w.open("ScriptsPlayers", 2)  # K_PLAYERS_NAMES_FOR_SCRIPTS_VERSION_2
    w.int(0)  # no side dictionaries
    w.int(len(sides))
    for side in sides:
        w.ascii(side)
    w.close()
    w.open("ObjectsList", 3)
    w.close()
    w.open("PolygonTriggers", 3)
    w.int(0)
    w.close()
    w.open("ScriptTeams", 1)  # K_LOCAL_TEAMS_VERSION_1
    for team in spec.get("teams", []):
        write_dict(w, team)
    w.close()
    w.open("WaypointsList", 1)
    w.int(0)
    w.close()
    chunky.body = bytearray(w.data)
    with open(out_scb, "wb") as out:
        out.write(chunky.serialize())


def extract(big, inner, out):
    data = open(big, "rb").read()
    if data[:4] not in (b"BIGF", b"BIG4"):
        raise ValueError("%s: not a .big archive" % big)
    count, = struct.unpack_from(">I", data, 8)
    pos = 16
    for _ in range(count):
        offset, size = struct.unpack_from(">II", data, pos)
        end = data.index(b"\0", pos + 8)
        name = data[pos + 8:end].decode("latin1")
        pos = end + 1
        if name.lower().replace("/", "\\") == inner.lower().replace("/", "\\"):
            open(out, "wb").write(data[offset:offset + size])
            return
    raise ValueError("%s not in %s" % (inner, big))


def main(argv):
    if len(argv) == 5 and argv[1] == "--extract":
        extract(argv[2], argv[3], argv[4])
        return 0
    if len(argv) == 4 and argv[1] == "--scb":
        with open(argv[2], encoding="utf-8") as spec:
            write_scb(json.load(spec), argv[3])
        return 0
    if len(argv) != 4:
        sys.stderr.write(__doc__)
        return 2
    add_scripts(argv[1], argv[2], json.load(open(argv[3])))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
