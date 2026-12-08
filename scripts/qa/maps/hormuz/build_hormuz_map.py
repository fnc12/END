#!/usr/bin/env python3
"""Build the skirmish map "Straight to Hormuz" (until 07/12/2026 "Strait of Hormuz"; the owner's pun) from nothing, through the END Editor's agent server only.

    build_hormuz_map.py <end-editor-cli> <Zero Hour data> <Generals data> <user Maps folder> [<test scripts.json>]

Starts `end-editor-cli --serve` on a free port with a throwaway store and sends only agent commands (Editor/README.md,
"Agent server"), the way an AI connected to the editor builds a map. The map is written as
<user Maps folder>/Straight to Hormuz/Straight to Hormuz.endmap (map.new names it and puts it in the game's map list as
"Straight to Hormuz (4)"). With <test scripts.json> (a list of scripts in add_map_scripts.py's form) a test copy is made: those
scripts are imported for the civilian player (the side whose scripts run as they are in a skirmish). Nothing of the game is written into the repository:
the map is made from the player's own game data. Exit code 0 when saved.

What the owner decided (docs/WORKDIR/planning/END-TERRAIN-EDITOR-DESIGN.md, "Hormuz" row, and END-MAP-IDEAS.md): a
sea strait splits the map into two shores and nobody reaches the other shore on foot; two neutral tech shipyards on
each shore (END-SHIPYARD-DESIGN.md 10, this folder's ../shipyard/map.ini and map.str); the island Kharg with oil
derricks and no rules of its own; the oil income follows the tension (hormuz.etg, END-TRIGGERS-DESIGN.md 13); the
computer players use ships (../shipyard/ai_additions.py, imported as a WorldBuilder script file); the third
playtest's fixes (the middle area clear of the bases, the derricks the neutral player's).

Everything else here is a PLACEHOLDER for the owner to correct (the doc's Hormuz section lists them): 4 players, two
per shore (north: an Iran-like coast, south: an Oman / Musandam-like coast), the strait running west to east with a
bend to the north in the middle, the size of Tournament B (3500 x 3500, border 30), Kharg in the middle of the strait
with 3 derricks, 2 derricks and one contested supply warehouse on each shore, a supply dock near each start, a beach
(ramp) next to each shipyard and two on Kharg, the skirmish AI's base areas per start, the areas the trigger set
counts deaths in (Strait Shore, Kharg, Center, Oil North, Oil South), the width of the shore band, the textures and the
hills.

Coordinates are world units from the playable area's south-west corner, +y north (as map.place and the radar).
"""
import json
import math
import os
import random
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
SHIPYARD = os.path.join(HERE, "..", "shipyard")
ADD_MAP_SCRIPTS = os.path.join(HERE, "..", "add_map_scripts.py")

NAME = "Straight to Hormuz"
SIZE = 3500  # playable width and height (Tournament B's)
BORDER_CELLS = 30
LAND = 30.0  # the shores' ground
SEA_BED = 8.0  # the strait's bottom
WATER = 22.0  # the water area "Strait" (the shipyard's docks want the shore 8 above the water)
SHORE_FEATHER = 20  # the slope from the land down to the sea bed: a cliff (impassable by the engine's rule)

# The coasts, west to east, past the map's edges (the strait runs off both sides). The water's edge lies about 13
# units landwards of these lines (where the feathered slope crosses the water's height).
NORTH_COAST = [(-400, 2080), (0, 2080), (400, 2120), (800, 2170), (1150, 2260), (1450, 2420), (1750, 2520),
               (2050, 2420), (2350, 2260), (2700, 2170), (3100, 2120), (3500, 2080), (3900, 2080)]
SOUTH_COAST = [(-400, 1160), (0, 1160), (400, 1150), (800, 1190), (1150, 1250), (1450, 1360), (1750, 1420),
               (2050, 1360), (2350, 1250), (2700, 1190), (3100, 1150), (3500, 1160), (3900, 1160)]
WATER_EDGE = 13  # how far landwards of a coast line the water meets the ground (14/22 of the feather)

# Kharg: an island in the middle of the strait (an ellipse), with beaches on its north and south side.
KHARG = (1750, 1970)
KHARG_RADII = (240, 170)

# Start positions (map.new's ring order: 1 south-west, then clockwise).
STARTS = {1: (700, 800), 2: (700, 2700), 3: (2800, 2700), 4: (2800, 800)}

# The four tech shipyards: name, x on the coast, shore. The sea is on the shipyard's -x side (shipyard/map.ini), so the
# north shore's face south (angle pi/2) and the south shore's north (-pi/2); each hangar stands 112 units from the
# water's edge, like look A (END-SHIPYARD-DESIGN.md 10.1).
SHIPYARDS = [("ShipyardSW", 900, "south"), ("ShipyardNW", 900, "north"), ("ShipyardNE", 2600, "north"),
             ("ShipyardSE", 2600, "south")]
HANGAR_FROM_WATER = 112
# A beach next to each shipyard, on the side of its base (a ramp from the sea bed up to the land), where an
# amphibious transport leaves the water and comes back.
BEACH_X = {"ShipyardSW": 600, "ShipyardNW": 600, "ShipyardNE": 2900, "ShipyardSE": 2900}
BEACH_WIDTH = 160

# The land's gentle roll: a grid of heights every RELIEF_SPACING units (terrain.heights), flat near the coasts (the
# shipyards and beaches want the shore at LAND) and around the bases.
RELIEF_SPACING = 100
# Hills: x, y, radius, height raised (deterministic, placeholders of the look).
HILLS = [
    # The north's foothills along its edge, between the two north bases.
    (1150, 3560, 260, 14), (1380, 3430, 220, 20), (1600, 3360, 230, 24), (1780, 3420, 260, 30), (1960, 3340, 210, 22),
    (2160, 3450, 240, 20), (2380, 3560, 250, 14), (1700, 3150, 120, 8), (1880, 3170, 110, 7),
    # The south's mountains along its edge, higher and rockier.
    (1100, -60, 280, 18), (1330, 120, 240, 26), (1560, 210, 250, 34), (1760, 130, 300, 42), (1960, 230, 230, 30),
    (2180, 100, 260, 26), (2420, -50, 280, 18), (1650, 430, 130, 10), (1880, 440, 120, 9),
    # The headland (Musandam-like): rocky hills near the south coast in the middle.
    (1580, 1150, 100, 14), (1720, 1210, 90, 18), (1880, 1140, 110, 15), (1800, 1060, 80, 9),
    # The corners behind the bases.
    (40, 3460, 220, 22), (260, 3560, 160, 14), (3460, 3460, 220, 22), (3240, 3560, 160, 14),
    (40, 40, 220, 20), (260, -60, 160, 14), (3460, 40, 220, 20), (3240, -60, 160, 14),
]
# Texture patches on the shores: x, y, radius, Terrain.ini type.
PATCHES = [
    (1200, 3000, 230, "SandLargeType3Rocky1"), (2300, 3020, 220, "SandLargeType3Rocky1"),
    (300, 2450, 200, "SandMediumType12Grassy"), (3200, 2430, 200, "SandMediumType12Grassy"),
    (1750, 2750, 180, "SandMediumType12Grassy"), (1250, 2550, 160, "SandMediumType12Grassy"),
    (2250, 2560, 160, "SandMediumType12Grassy"),
    (1200, 500, 230, "SandLargeType3Rocky1"), (2300, 480, 220, "SandLargeType3Rocky1"),
    (300, 950, 180, "SandMediumType12Grassy"), (3200, 960, 180, "SandMediumType12Grassy"),
    (1750, 880, 200, "SandLargeType3Rocky1"),
]

KHARG_DERRICKS = [(1660, 2020), (1840, 2020), (1750, 1920)]
DERRICKS = KHARG_DERRICKS + [
            (1450, 2800), (2050, 2800),  # north shore
            (1450, 750), (2050, 750)]  # south shore
SUPPLY_DOCKS = [(380, 500), (380, 3000), (3120, 3000), (3120, 500)]  # one near each start
CONTESTED_SUPPLIES = [(1750, 2830), (1750, 720)]  # one in the middle of each shore

# (07/12/2026, the owner's design) A small town with streets on the hills in the middle of each shore's far edge, north
# and south. The battleship's artillery covers the shore near the water, the towns not: they stand on a plateau
# TOWN_HEIGHT high, and the battleship's gun (shipyard/map.ini, EndBattleshipGun) cannot aim at anything 10 or more above
# the ship (its pitch limits, EA's for that gun, with PitchLimitsGroundTargets for a force attack on the ground too); a
# ship floats at 26, so ground from 36 up is out of its reach. Its range (525 since 07/12/2026, 1.5 times the Tomahawk's)
# and its other ships' guns do not reach that far from the water either (the towns are about 800 inland). Going through a town is part of the plan: a free square in its middle holds a GLA Tunnel Network or
# a Sneak Attack exit that the sea cannot shell, so a tunnel from shore to shore becomes possible. Every position,
# building and size here is a PLACEHOLDER (the doc's Hormuz section): stock civilian buildings and props by name.
TOWN_HEIGHT = LAND + 26  # the plateau: 56
TOWN_HALF = (270, 190)  # the flat top's half width (x) and half depth (inland)
TOWN_FEATHER = 220  # the slope down to the land, gentle enough to walk (26 over 220)
# name, centre, inland direction (+1: north, the town's far side towards the map's edge)
TOWNS = [("Town North", (1760, 3300), 1), ("Town South", (1760, 230), -1)]
TOWN_SQUARE = (70, 30, 140)  # the square for a tunnel: half width, from / to inland of the main street
# Buildings: template, local x (east), local y (inland), facing the main street (local y 0) or the square.
TOWN_BUILDINGS = [
    ("MogadishuShop01", -225, -70), ("MogadishuHouse02", -105, -70), ("MogadishuShop02", 105, -70),
    ("MogadishuHouse05", 225, -70),
    ("MogadishuHouse03", -225, 80), ("MogadishuSmallApartment", -105, 85), ("MogadishuArchedHouse", 115, 85),
    ("MogadishuHouse08", 225, 80), ("MogadishuDome", 0, 160), ("MogadishuHouse11", -225, 160),
    ("MogadishuHouse13", 225, 160),
]
# Props: template, local x, local y, angle.
TOWN_PROPS = [
    ("MogadishuWell", -50, 120, 0.0), ("FoodCart", 55, 45, 0.6), ("FoodCart02", -165, 25, 1.2), ("Cart", 160, -25, 2.0),
    ("Crate01", -60, -35, 0.3), ("Crate02", -48, -42, 0.9), ("BigWoodenBarrels", 60, -38, 0.0),
    ("TreePalm1short", -80, 150, 0.0), ("TreePalm2short", 80, 150, 1.0), ("TreePalm03", -260, -140, 0.4),
    ("TreePalm04", 260, -140, 2.1),
] + [("StreetLamp", x, side * 24, 0.0) for x in (-200, -120, -40, 40, 120, 200) for side in (-1, 1)]
TOWN_STREET = "Cobble02"
TOWN_SQUARE_TEXTURE = "CobblestoneType1"
TOWN_GROUND = "DirtMediumType8"

# Areas the trigger set counts deaths in (hormuz.etg's rules over this map's areas). Center: a square around Kharg,
# side 1150 like Hormuz Playtest 3's, clear of every base (the inner perimeters end at x 1100 and 2400).
CENTER = (1175, 1395, 2325, 2545)
OIL_NORTH = [(1300, 2650), (2200, 2650), (2200, 2960), (1300, 2960)]
OIL_SOUTH = [(1300, 600), (2200, 600), (2200, 900), (1300, 900)]
# Strait Shore: the water and a band of each shore this wide from the coast line (the owner's playtest of 08/12/2026:
# the computer's ships fought right off his shore all game and the oil price stayed at 100; a death on the shore, the
# shipyard itself or a Patriot next to it, did not count, the water area "Strait" ends 60 units onto the land). 180 takes
# in the shipyards (the hangar's centre 125 from the coast line, its back 187) and what stands next to them, never more
# than the main bases' areas allow: the band stops at their InnerPerimeter (y 1000 and 2400 within their x range). A
# starting value for the playtest.
SHORE_BAND = 180


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def escaped(text):
    # Inside a command argument a line break is \n, a tab \t, a backslash \\ (README, "Command format").
    return text.replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t")


class AgentServer:
    def __init__(self, address):
        self.address = address

    def get(self, path):
        with urllib.request.urlopen(self.address + path) as answer:
            return json.load(answer)

    def command(self, *parts):
        body = "\t".join([parts[0]] + [escaped(part) for part in parts[1:]]).encode("utf-8")
        request = urllib.request.Request(self.address + "/command?timeout=600000", data=body, method="POST")
        try:
            with urllib.request.urlopen(request) as answer:
                data = json.load(answer)
                status = answer.status
        except urllib.error.HTTPError as error:
            data = json.load(error)
            status = error.code
        note = data.get("note", data.get("error", ""))
        print("%d %s %s" % (status, parts[0], note[:160]))
        if status != 200 or not data.get("ok", False):
            raise SystemExit("refused: %s" % "\t".join(part[:200] for part in parts))
        return data


def along(line, x):
    """The y of a polyline at x."""
    for (x0, y0), (x1, y1) in zip(line, line[1:]):
        if x0 <= x <= x1:
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0)
    raise ValueError("x %s outside the line" % x)


def points(pairs):
    return ";".join("%d,%d" % (round(x), round(y)) for x, y in pairs)


def coast(line, shift, first=-400, last=3900, step=50, wobble=0):
    """The coast line every `step` units, moved `shift` in y, with a small deterministic wobble (not a straight edge)."""
    result = []
    for x in range(first, last + 1, step):
        y = along(line, x) + shift
        if wobble:
            y += wobble * (math.sin(x / 97.0) + 0.6 * math.sin(x / 41.0 + 1.3))
        result.append((x, y))
    return result


def sea_polygon(shift=0, wobble=0, first=-400, last=3900):
    """The strait between the two coasts, each moved `shift` towards the land (a negative shift: towards the water)."""
    north = coast(NORTH_COAST, shift, first, last, wobble=wobble)
    south = coast(SOUTH_COAST, -shift, first, last, wobble=-wobble)
    return north + list(reversed(south))


def shore_band_polygon(width=SHORE_BAND):
    """The strait and `width` units of each shore (the coast lines moved landwards), cut at the main bases' inner
    perimeters (perimeters()): a death in a base never counts as one at the shore."""
    north = []
    south = []
    for (x, y_north), (_, y_south) in zip(coast(NORTH_COAST, width), coast(SOUTH_COAST, -width)):
        in_bases = x <= 1100 or x >= 2400  # the inner perimeters' x ranges
        north.append((x, min(y_north, 2400) if in_bases else y_north))
        south.append((x, max(y_south, 1000) if in_bases else y_south))
    return north + list(reversed(south))


def ellipse(center, radii, grow=0, count=28):
    cx, cy = center
    rx, ry = radii
    result = []
    for index in range(count):
        angle = 2 * math.pi * index / count
        # A little irregular, the same every run.
        bump = 1.0 + 0.08 * math.sin(3 * angle + 0.5) + 0.05 * math.sin(5 * angle)
        result.append((cx + (rx * bump + grow) * math.cos(angle), cy + (ry * bump + grow) * math.sin(angle)))
    return result


def relief_grid():
    """The land's gentle roll: (x0, y0, columns, rows, values row by row from the south). Never below LAND; flat within
    300 units of a coast line, 450 of a start position and 200 of Kharg."""
    x0 = y0 = -300
    columns = rows = (SIZE + 600) // RELIEF_SPACING + 1
    values = []
    for row in range(rows):
        y = y0 + row * RELIEF_SPACING
        for column in range(columns):
            x = x0 + column * RELIEF_SPACING
            distance = min(abs(y - along(NORTH_COAST, x)), abs(y - along(SOUTH_COAST, x)))
            for sx, sy in STARTS.values():
                distance = min(distance, math.hypot(x - sx, y - sy) - 150)
            weight = max(0.0, min(1.0, (distance - 300) / 250))
            bump = 2.5 + 1.6 * math.sin(x / 260.0 + 0.7) * math.cos(y / 310.0 - 0.4) + 0.9 * math.sin((x + y) / 170.0)
            values.append(LAND + round(max(0.0, bump) * weight / 0.625) * 0.625)
    return x0, y0, columns, rows, values


def kharg_beaches():
    """Two ramps on Kharg, north and south, from the sea bed up to its top."""
    kx, ky = KHARG
    return [((kx, ky + 330, SEA_BED), (kx, ky + 110, LAND)), ((kx, ky - 330, SEA_BED), (kx, ky - 110, LAND))]


def cliff_clicks():
    """A point on each stretch of steep coast between two beaches, and on each half of Kharg's edge."""
    clicks = []
    for line, side in ((NORTH_COAST, 1), (SOUTH_COAST, -1)):
        for x in (150, 1750, 3350):
            clicks.append((x, along(line, x) + side * 8))
    kx, ky = KHARG
    rx, _ = KHARG_RADII
    clicks += [(kx - rx - 5, ky), (kx + rx + 5, ky)]
    return clicks


def props():
    """Decoration (template, x, y, angle): palms along the coasts, desert shrubs over the land, rock clusters on the
    hills. Deterministic; none where the bases, shipyards, beaches, derricks and supplies stand."""
    chooser = random.Random(1979)
    keep_clear = [(x, y, 560) for x, y in STARTS.values()]
    for name, x, shore in SHIPYARDS:
        px, py, _ = shipyard_place(name, x, shore)
        keep_clear.append((px, py, 280))
        keep_clear.append((BEACH_X[name], along(NORTH_COAST if shore == "north" else SOUTH_COAST, BEACH_X[name]), 230))
    keep_clear += [(x, y, 170) for x, y in DERRICKS + SUPPLY_DOCKS + CONTESTED_SUPPLIES]
    # The towns (their plateau and its slope) have their own props.
    keep_clear += [(cx, cy, TOWN_HALF[0] + TOWN_FEATHER // 2) for _, (cx, cy), _ in TOWNS]

    def clear(x, y):
        if not (60 <= x <= SIZE - 60 and 60 <= y <= SIZE - 60):
            return False
        if along(SOUTH_COAST, x) - 40 < y < along(NORTH_COAST, x) + 40:
            return False  # the water and the coast's slope
        return all(math.hypot(x - cx, y - cy) > radius for cx, cy, radius in keep_clear)

    placed = []

    def scatter(templates, count, where):
        tries = 0
        while count > 0 and tries < count * 60:
            tries += 1
            x, y = where()
            if clear(x, y) and all(math.hypot(x - px, y - py) > 45 for _, px, py, _ in placed):
                placed.append((chooser.choice(templates), x, y, chooser.uniform(0, 2 * math.pi)))
                count -= 1

    def near_coast():
        x = chooser.uniform(0, SIZE)
        if chooser.random() < 0.5:
            return x, along(NORTH_COAST, x) + chooser.uniform(70, 260)
        return x, along(SOUTH_COAST, x) - chooser.uniform(70, 260)

    def anywhere():
        return chooser.uniform(0, SIZE), chooser.uniform(0, SIZE)

    def on_hills():
        x, y, radius, _ = chooser.choice([hill for hill in HILLS if hill[3] >= 14])
        angle = chooser.uniform(0, 2 * math.pi)
        distance = chooser.uniform(0, radius * 0.9)
        return x + distance * math.cos(angle), y + distance * math.sin(angle)

    scatter(["TreePalm1", "TreePalm2", "TreePalm03", "TreePalm04", "TreePalm1short", "TreePalm2short"], 34, near_coast)
    scatter(["DesertShrub%02d" % number for number in range(1, 14)], 70, anywhere)
    scatter(["RockClusterLarge01", "RockClusterMedium01"], 16, on_hills)
    return placed


def town_point(town, local_x, local_y):
    """A town's local point (x east, y inland from its main street) in world units."""
    _, (cx, cy), inland = town
    return cx + local_x, cy + inland * local_y


def town_rect(town, half_x, low_y, high_y):
    """A rectangle of the town's local space (y from low to high inland) as world points."""
    corners = [(-half_x, low_y), (half_x, low_y), (half_x, high_y), (-half_x, high_y)]
    return [town_point(town, x, y) for x, y in corners]


def town_objects(town):
    """The town's buildings and props as (template, x, y, angle): a building faces the main street (or the square)."""
    _, _, inland = town
    placed = []
    for template, x, y in TOWN_BUILDINGS:
        # Facing the street: north of it the building looks south, south of it north (local), mirrored for the south town.
        facing = -math.pi / 2 if y > 0 else math.pi / 2
        wx, wy = town_point(town, x, y)
        placed.append((template, wx, wy, facing * inland))
    for template, x, y, angle in TOWN_PROPS:
        wx, wy = town_point(town, x, y)
        placed.append((template, wx, wy, angle))
    return placed


def shipyard_place(name, x, shore):
    edge = along(NORTH_COAST if shore == "north" else SOUTH_COAST, x)
    if shore == "north":
        return x, edge + WATER_EDGE + HANGAR_FROM_WATER, math.pi / 2
    return x, edge - WATER_EDGE - HANGAR_FROM_WATER, -math.pi / 2


def beach(x, shore):
    """A ramp from the sea bed 140 units out in the water up to the land 120 units in."""
    edge = along(NORTH_COAST if shore == "north" else SOUTH_COAST, x)
    direction = 1 if shore == "north" else -1
    return (x, edge - direction * 140, SEA_BED), (x, edge + direction * 140, LAND)


def perimeters(start):
    """The skirmish AI's base areas of a start: InnerPerimeter<n> (the base) and OuterPerimeter<n> (up to the water's
    edge, with the shore's shipyard and beach), the polygon triggers its stock scripts read as [Skirmish]MyInnerPerimeter
    and MyOuterPerimeter."""
    sx, sy = STARTS[start]
    west = sx < SIZE / 2
    north = sy > SIZE / 2
    x0, x1 = (100, 1100) if west else (2400, 3400)
    y0, y1 = (2400, 3400) if north else (100, 1000)
    inner = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    ox0, ox1 = (40, 1450) if west else (2050, 3460)
    line = NORTH_COAST if north else SOUTH_COAST
    shore = [(x, along(line, x)) for x in range(ox0, ox1 + 1, 50)]
    if ox1 % 50:
        shore.append((ox1, along(line, ox1)))
    far = 3460 if north else 40
    outer = shore + [(ox1, far), (ox0, far)]
    return inner, outer


def trigger_text():
    """hormuz.etg's rules (the same as the test map HormuzTest and the playtest maps) over this map's areas: the
    condition naming the areas of Tournament B becomes this map's; the comments outside the triggers are left out (the
    map file keeps comments only inside a trigger)."""
    with open(os.path.join(HERE, "hormuz.etg"), encoding="utf-8") as source:
        text = source.read()
    names = ["Strait Shore", "Kharg", "Center", "Oil North", "Oil South"]
    condition = " or ".join('area.contains(area("%s"), event.object())' % name for name in names)
    text, count = re.subn(r'area\.contains\(area\("Center"\)[^\n]*', condition, text)
    if count != 3:
        raise SystemExit("hormuz.etg: %d area conditions found, 3 expected" % count)
    return "\n".join(line for line in text.split("\n") if not line.startswith("//"))


# The escapes of a map.str string, as the game reads them (GameTextManager::translateCopy, end_map::MapStringFile):
# \n a line break, \t a tab, \\ \' \" \? the character; any other escaped character stands for itself.
STRING_ESCAPES = {"n": "\n", "t": "\t"}


def unescape(text):
    out = []
    index = 0
    while index < len(text):
        if text[index] == "\\" and index + 1 < len(text):
            out.append(STRING_ESCAPES.get(text[index + 1], text[index + 1]))
            index += 2
        else:
            out.append(text[index])
            index += 1
    return "".join(out)


def strings(path):
    """A map.str: LABEL, "text", END blocks; the text as the game shows it (its escapes read: a "\\n" is a line
    break, as in the game's own strings)."""
    with open(path, encoding="utf-8") as source:
        lines = [line.strip() for line in source.read().split("\n")]
    return [(line, unescape(lines[index + 1].strip('"'))) for index, line in enumerate(lines) if line.startswith("MAP:")]


def neutral_team(agent):
    for player in agent.get("/map/players")["players"]:
        if player["neutral"]:
            return player["team"]
    raise SystemExit("the map has no neutral player")


def build(agent, user_maps, work, test_scripts=None):
    agent.command("maps.user", user_maps)
    # 1. The map: land at 30 everywhere, four start positions.
    agent.command("map.new", NAME, str(SIZE // 10), str(SIZE // 10), str(BORDER_CELLS), "%g" % LAND,
                  "SandLargeType3", "4", "replace")
    for number, (x, y) in STARTS.items():
        agent.command("map.start", str(number), "%d,%d" % (x, y))

    # 2. Relief. First a gentle roll of the land away from the coasts and the bases (a coarse grid of heights), then
    # the strait: the sea bed, its edge a steep slope (a cliff) all along both coasts.
    x0, y0, columns, rows, values = relief_grid()
    agent.command("terrain.heights", "%d,%d" % (x0, y0), str(RELIEF_SPACING), str(columns), str(rows),
                  ",".join("%g" % value for value in values))
    agent.command("terrain.height", "polygon:" + points(sea_polygon(wobble=12)), "set", "%g" % SEA_BED,
                  str(SHORE_FEATHER))
    # Kharg rises from it, flat on top.
    agent.command("terrain.height", "polygon:" + points(ellipse(KHARG, KHARG_RADII)), "at_least", "%g" % LAND,
                  str(SHORE_FEATHER))
    # The hills: the north's (Iran-like) foothills along its edge between the bases, the south's (Oman-like)
    # mountains along its edge and rocky hills on the headland, hills in the corners.
    for x, y, radius, height in HILLS:
        agent.command("terrain.height", "disc:%d,%d,%d" % (x, y, radius), "raise", "%g" % height, "%d" % (radius * 0.8))
    agent.command("terrain.smooth", "rect:1000,2900,2500,3600", "0.5", "2")
    agent.command("terrain.smooth", "rect:1000,-100,2500,700", "0.5", "2")
    # The towns' plateaus on those hills, flat on top, a walkable slope around.
    for town in TOWNS:
        top = town_rect(town, TOWN_HALF[0], -TOWN_HALF[1], TOWN_HALF[1])
        agent.command("terrain.height", "polygon:" + points(top), "set", "%g" % TOWN_HEIGHT, str(TOWN_FEATHER))
    # Beaches: a ramp next to each shipyard and two on Kharg.
    for name, _, shore in SHIPYARDS:
        low, high = beach(BEACH_X[name], shore)
        agent.command("terrain.ramp", "%d,%d,%g" % low, "%d,%d,%g" % high, str(BEACH_WIDTH))
    for low, high in kharg_beaches():
        agent.command("terrain.ramp", "%d,%d,%g" % low, "%d,%d,%g" % high, str(BEACH_WIDTH))

    # 3. Water: the strait at 22 (its outline a little landwards of the coasts, over the slope). The trigger set's area
    # "Strait" is this water area (a polygon trigger like the others: area("Strait") finds it by its name); the trigger set
    # counts deaths in "Strait Shore" (7. below), the water and a band of each shore.
    agent.command("water.area", "Strait", "%g" % WATER, "polygon:" + points(sea_polygon(shift=60)))

    # 4. Textures (Terrain.ini types of the game). The two shores in two sands with patches, the sea bed wet near the
    # coasts and deep blue in the middle, the cliffs of the coasts in rock (stretched over the slope), light sand on the
    # beaches, rock on the hills.
    north_land = [(-300, 3800), (3800, 3800)] + list(reversed(coast(NORTH_COAST, 0, -300, 3800)))
    agent.command("terrain.paint", "polygon:" + points(north_land), "SandLargeType4")
    for x, y, radius, texture in PATCHES:
        agent.command("terrain.paint", "polygon:" + points(ellipse((x, y), (radius, radius * 0.7), count=12)), texture)
    agent.command("terrain.paint", "polygon:" + points(sea_polygon(shift=40)), "SandType3wet")
    agent.command("terrain.paint", "polygon:" + points(sea_polygon(shift=-90, wobble=25)), "SandMediumType9blue2")
    agent.command("terrain.paint", "path:60;" + points(coast(NORTH_COAST, 20, -300, 3800)), "CliffLargeType9")
    agent.command("terrain.paint", "path:60;" + points(coast(SOUTH_COAST, -20, -300, 3800)), "CliffLargeType9")
    agent.command("terrain.paint", "polygon:" + points(ellipse(KHARG, KHARG_RADII, grow=20)), "CliffLargeType9")
    agent.command("terrain.paint", "polygon:" + points(ellipse(KHARG, KHARG_RADII, grow=-25)), "SandMediumType7")
    for x, y, radius, height in HILLS:
        if height >= 14:
            agent.command("terrain.paint", "polygon:" + points(ellipse((x, y), (radius * 0.75, radius * 0.6), count=12)),
                          "RocksType6")
    for name, _, shore in SHIPYARDS:
        x = BEACH_X[name]
        edge = along(NORTH_COAST if shore == "north" else SOUTH_COAST, x)
        inland = edge + (160 if shore == "north" else -160)
        agent.command("terrain.paint", "rect:%d,%d,%d,%d" % (x - BEACH_WIDTH // 2 - 10, min(edge, inland),
                                                             x + BEACH_WIDTH // 2 + 10, max(edge, inland)),
                      "SandMediumType13b")
    kx, ky = KHARG
    for low_y, high_y in ((ky + 90, ky + 200), (ky - 200, ky - 90)):
        agent.command("terrain.paint", "rect:%d,%d,%d,%d" % (kx - BEACH_WIDTH // 2 - 10, low_y, kx + BEACH_WIDTH // 2 + 10,
                                                             high_y), "SandMediumType13b")
    for x, y in DERRICKS:
        agent.command("terrain.paint", "disc:%d,%d,60" % (x, y), "Cobble02")
    # The towns: packed earth on the plateau, a main street, two cross streets, the square, and a road down the slope
    # towards the strait.
    for town in TOWNS:
        agent.command("terrain.paint", "polygon:" + points(town_rect(town, TOWN_HALF[0] + 20, -TOWN_HALF[1] - 20,
                                                                    TOWN_HALF[1] + 20)), TOWN_GROUND)
        main_street = [town_point(town, -TOWN_HALF[0], 0), town_point(town, TOWN_HALF[0], 0)]
        agent.command("terrain.paint", "path:36;" + points(main_street), TOWN_STREET)
        for x in (-165, 165):
            agent.command("terrain.paint", "path:28;" + points([town_point(town, x, -TOWN_HALF[1]),
                                                                town_point(town, x, TOWN_HALF[1])]), TOWN_STREET)
        road = [town_point(town, 0, 0), town_point(town, 0, -TOWN_HALF[1] - TOWN_FEATHER - 60)]
        agent.command("terrain.paint", "path:36;" + points(road), TOWN_STREET)
        half, low, high = TOWN_SQUARE
        agent.command("terrain.paint", "polygon:" + points(town_rect(town, half, low, high)), TOWN_SQUARE_TEXTURE)
    # The stretched cliff texture on the slopes (WorldBuilder's cliff texture mode: from one steep cell it follows the
    # steep cells of that texture around it), one click per stretch of coast between two beaches and per half of Kharg.
    for x, y in cliff_clicks():
        agent.command("terrain.cliff_texture", "%d,%d" % (x, y))

    # 5. The map's own objects (the shipyard and its ships) and strings.
    with open(os.path.join(SHIPYARD, "map.ini"), encoding="utf-8") as source:
        agent.command("map.ini.set", source.read())
    for label, text in strings(os.path.join(SHIPYARD, "map.str")) + strings(os.path.join(HERE, "map.str")):
        agent.command("map.str.set", label, text)

    # 6. Objects, all the neutral player's (the engine's owner of a tech building nobody holds; the derricks pay
    # nobody until captured, END-TRIGGERS-DESIGN.md 13.3).
    team = neutral_team(agent)
    for name, x, shore in SHIPYARDS:
        px, py, angle = shipyard_place(name, x, shore)
        placed = agent.command("map.place", "EndTechShipyard", "%d" % px, "%d" % py, "%.7f" % angle, team)
        agent.command("selection.set", str(placed["object"]))
        agent.command("selection.property", "objectName", "string", name)
    for x, y in DERRICKS:
        agent.command("map.place", "TechOilDerrick", str(x), str(y), "0", team)
    for x, y in SUPPLY_DOCKS:
        agent.command("map.place", "SupplyDock", str(x), str(y), "0", team)
    for x, y in CONTESTED_SUPPLIES:
        agent.command("map.place", "SupplyWarehouse", str(x), str(y), "0", team)
    for template, x, y, angle in props():
        agent.command("map.place", template, "%d" % x, "%d" % y, "%.3f" % angle, team)
    for town in TOWNS:
        for template, x, y, angle in town_objects(town):
            agent.command("map.place", template, "%d" % x, "%d" % y, "%.3f" % angle, team)
    agent.command("selection.set", "")

    # 7. Areas: the skirmish AI's base areas, and those of the trigger set.
    for number in sorted(STARTS):
        inner, outer = perimeters(number)
        agent.command("polygon.create", "InnerPerimeter%d" % number, points(inner))
        agent.command("polygon.create", "OuterPerimeter%d" % number, points(outer))
    agent.command("polygon.create", "Strait Shore", points(shore_band_polygon()))
    agent.command("polygon.create", "Kharg", points(ellipse(KHARG, KHARG_RADII, grow=40, count=16)))
    x0, y0, x1, y1 = CENTER
    agent.command("polygon.create", "Center", points([(x0, y0), (x1, y0), (x1, y1), (x0, y1)]))
    agent.command("polygon.create", "Oil North", points(OIL_NORTH))
    agent.command("polygon.create", "Oil South", points(OIL_SOUTH))
    # The towns' plateaus (the flat tops) and their squares, by name (for the checks and the map's next triggers).
    for town in TOWNS:
        name = town[0]
        agent.command("polygon.create", name, points(town_rect(town, TOWN_HALF[0], -TOWN_HALF[1], TOWN_HALF[1])))
        half, low, high = TOWN_SQUARE
        agent.command("polygon.create", name + " Square", points(town_rect(town, half, low, high)))

    # 8. The trigger set: tension and the oil price.
    agent.command("triggers.set_all_text", trigger_text())
    errors = agent.get("/map/triggers")["errors"]
    if errors:
        raise SystemExit("trigger errors: %s" % errors)

    # 9. The computer players' ships: shipyard/ai_additions.py's teams and "[END additions] ships" groups, as a
    # WorldBuilder script file imported like WorldBuilder's Script dialog does.
    spec = os.path.join(work, "ai-additions.json")
    scb = os.path.join(work, "ai-additions.scb")
    subprocess.run([sys.executable, "-I", os.path.join(SHIPYARD, "ai_additions.py"), spec], check=True)
    subprocess.run([sys.executable, "-I", ADD_MAP_SCRIPTS, "--scb", spec, scb], check=True)
    agent.command("scripts.import", scb)
    if test_scripts:
        with open(test_scripts, encoding="utf-8") as source:
            test_spec = {"sideGroups": [{"side": "PlyrCivilian", "group": "Test", "scripts": json.load(source)}]}
        test_spec_path = os.path.join(work, "test-scripts.json")
        with open(test_spec_path, "w", encoding="utf-8") as out:
            json.dump(test_spec, out)
        test_scb = os.path.join(work, "test-scripts.scb")
        subprocess.run([sys.executable, "-I", ADD_MAP_SCRIPTS, "--scb", test_spec_path, test_scb], check=True)
        agent.command("scripts.import", test_scb)

    # 10. Checks on what the editor holds, then save.
    shipyards = agent.get("/map/objects?template=EndTechShipyard")["objects"]
    derricks = agent.get("/map/objects?template=TechOilDerrick")["objects"]
    if len(shipyards) != len(SHIPYARDS) or len(derricks) != len(DERRICKS):
        raise SystemExit("on the map: %d shipyards, %d derricks" % (len(shipyards), len(derricks)))
    owners = {row["owner"] for row in shipyards + derricks}
    if owners != {team}:
        raise SystemExit("owners: %s" % sorted(owners))
    path = os.path.join(user_maps, NAME, NAME + ".endmap")
    agent.command("map.save", path)
    return path


def main(argv):
    if len(argv) not in (5, 6):
        sys.stderr.write(__doc__)
        return 2
    cli, zh_data, generals_data, user_maps = argv[1], argv[2], argv[3], os.path.abspath(argv[4])
    os.makedirs(user_maps, exist_ok=True)
    work = tempfile.mkdtemp(prefix="hormuz-map-")
    port = free_port()
    server = subprocess.Popen([cli, zh_data, "--base", generals_data, "--db", os.path.join(work, "store.sqlite"),
                               "--serve", str(port)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        agent = AgentServer("http://127.0.0.1:%d" % port)
        for _ in range(600):
            try:
                agent.get("/wait?until=work&timeout=600000")
                break
            except (urllib.error.URLError, ConnectionError):
                time.sleep(0.2)
        path = build(agent, user_maps, work, os.path.abspath(argv[5]) if len(argv) == 6 else None)
        print("saved %s" % path)
    finally:
        server.terminate()
        server.wait()
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
