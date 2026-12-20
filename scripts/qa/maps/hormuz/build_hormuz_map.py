#!/usr/bin/env python3
"""Build the skirmish map "Straight to Hormuz" (until 07/12/2026 "Strait of Hormuz"; the owner's pun) from nothing, through the END Editor's agent server only.

    build_hormuz_map.py <end-editor-cli> <Zero Hour data> <Generals data> <user Maps folder> [<test scripts.json>]
    build_hormuz_map.py <end-editor-cli> <Zero Hour data> <Generals data> <user Maps folder> [--copy <user Maps folder> <test scripts.json>]...

Starts `end-editor-cli --serve` on a free port with a throwaway store and sends only agent commands (Editor/README.md,
"Agent server"), the way an AI connected to the editor builds a map. The map is written as
<user Maps folder>/Straight to Hormuz/Straight to Hormuz.endmap (map.new names it and puts it in the game's map list as
"Straight to Hormuz (4)"). With <test scripts.json> (a list of scripts in add_map_scripts.py's form) a test copy is made: those
scripts are imported for the civilian player (the side whose scripts run as they are in a skirmish). A <test scripts>.ini next to it, when
present, is added to the map's INI (11/12/2026: a test copy that changes an object). With --copy (19/12/2026) the map is
made and then each test copy from it in the same editor session (test_copy): the same files, one map build instead of one
per copy. Nothing of the game is written into the repository:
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
hills, and the dressing (09/12/2026: texture patches, a small roll, shrubs, palms, rocks, wrecks, clutter, roads; see
"The dressing" below, checked by check_base_areas.py).

Coordinates are world units from the playable area's south-west corner, +y north (as map.place and the radar).
"""
import concurrent.futures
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
# The beach's sides: from the ramp's edge the ground goes back to the coast's own over this many units (a smooth step),
# so the beach is a cove with sloping sides. Until 15/12/2026 a beach was a straight ramp with sheer sides, painted as a
# rectangle: a light rectangle with hard edges and a coast line in steps next to every shipyard (the owner's playtest).
BEACH_SHOULDER = 120
# The sample spacing of the terrain (world units): the beach's heights are written sample by sample.
SAMPLE = 10

# The land's gentle roll: a grid of heights every RELIEF_SPACING units (terrain.heights), flat near the coasts (the
# shipyards and beaches want the shore at LAND) and around the bases.
RELIEF_SPACING = 50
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


# How many read-only GETs go to the agent server at once (it keeps at most 32 connections).
PARALLEL_READS = 16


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

    def get_many(self, paths):
        """The answers to read-only GETs, in the order of `paths`. Each request waits for the server's next tick (about
        10 ms idle, much longer at nice 19 on a busy Mac): sent a few at a time they share the ticks. Never for commands
        (they change the map and must keep their order)."""
        with concurrent.futures.ThreadPoolExecutor(max_workers=PARALLEL_READS) as pool:
            return list(pool.map(self.get, paths))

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
    300 units of a coast line and 450 of a start position; the dressing's roll and dunes on top (dress_relief)."""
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
            values.append(LAND + round((max(0.0, bump) * weight + dress_relief(x, y)) / 0.625) * 0.625)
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


# The dressing (09/12/2026, the owner: "the map looks empty and bare, large perfectly flat plain areas, boring to look
# at; break them up the way EA's own maps do, without changing gameplay").
#
# What EA's desert and coastal skirmish maps do on flat ground (read through the editor's agent server: Tournament Desert,
# Tournament B, Desert Fury, Golden Oasis, Sand Serpent, Dust Devil, Twilight Flame, Bombardment Beach, Tournament Island,
# Final Crusade, Bitter Winter, GLA01): one main sand on 40-60 % of the cells broken by 5 to 12 other sands, dirts, rocky
# and scrubby grounds in patches of 100-400 units (3900-10700 blend tiles a map); about half the ground flat, a quarter a
# gentle roll (a step of 0.1-2 every 20 units); 480-1800 objects, 22-280 a km2 (Tournament B, this map's size: 825),
# mostly shrubs and trees in clumps (300-600) and roads (dirt roads and tracks between the bases, the oil and the
# towns, 150-650 road points), a few dozen rocks and rock clusters, a little clutter (barrels, drums, tires, crates,
# carts, walls) by the buildings and roads; 20-70 objects within 400 of a start, nearly all shrubs and roads.
#
# Here the same means, stock textures and objects by name only: texture patches over both shores (DRESS_TEXTURES),
# scrub under shrub clumps, rocky ground under rocks; a small roll and a few low dunes on open land; shrub clumps, palm
# groves, an oasis per shore, rock outcrops, wrecks and rubble of earlier fights, beach clutter and fishing camps on the
# coasts, oil field clutter at the derricks, more life on Kharg and in the towns; dirt roads between each shore's bases
# through its oil field, tracks from each base to its shipyard and beach, a power line along each shore road.
#
# Gameplay stays as it was:
# - Nothing blocks a path: the pathfinder goes around STRUCTUREs and fences only (Pathfinder::classifyObjectFootprint);
#   no building, wall, fence or sandbag is added. Nothing selectable, capturable or garrisonable.
# - A base area (InnerPerimeter<n>) keeps its heights but for a light roll far from the start, and holds only what a
#   new building removes (SHRUBBERY or CLEARED_BY_BUILD: BuildAssistant::isRemovableForConstruction), none of it within
#   DRESS_START_SOFT of the start; check_base_areas.py checks the built map.
# - The shipyards, beaches, derricks, supplies, the towns' squares, Kharg's beaches and the water keep their ground.
# - The roll is never below the land's height, and none near a coast, a base, a derrick, a supply or a town.
# Every number here is a PLACEHOLDER of the look (the doc's Hormuz section), the same every run (DRESS_SEED).
DRESS_SEED = 909
DRESS_START_CLEAR = 520  # no roll and nothing that blocks a building within this of a start position
DRESS_START_SOFT = 170  # no shrub or clutter within this of a start position (the Command Center and its Dozer)
DRESS_BASE_ROLL = 0.4  # the share of the roll in a base area
# Texture patches: the north (Iran-like, golden sand SandLargeType4) and the south (Oman-like, paler SandLargeType3).
DRESS_TEXTURES = {
    "north": ["SandMediumType11", "DirtMediumType12", "DirtMediumType12", "SandType3wavy", "SandLargeType4Grassy",
              "SandLargeType4Grassy", "DirtMediumType13", "SandMediumType9", "SandType6", "SandMediumType5c"],
    "south": ["SandLargeType3Rocky2", "DirtMediumType9", "DirtMediumType9", "SandMediumType10", "SandMediumType7",
              "SandLargeType3Grassy", "SandLargeType3Grassy", "SandMediumType8", "SandMediumType2", "DirtMediumType8"],
}
DRESS_SCRUB = {"north": "GrassMediumType35", "south": "SandLargeType3Grassy"}
DRESS_ROCKY = {"north": "SandLargeType3Rocky1", "south": "SandMediumType7Rocky"}
DRESS_BURNT = "SandType1dark"
DRESS_RUIN_GROUND = "DirtMediumType10"
DRESS_KHARG_GROUND = ["DirtMediumType12", "DirtMediumType13"]
SHRUBS = {
    "north": ["DesertShrub%02d" % number for number in range(1, 14)] + ["Bush06", "Bush11", "Bush11", "TreeDogwood3",
                                                                          "TreeDogwood8", "TreeDogwood8"],
    "south": ["DesertShrub%02d" % number for number in range(1, 14)] + ["Bush05", "Bush16", "TreeBurnedStump",
                                                                          "TreeDogwood1", "TreeDogwood4"],
}
PALMS = ["TreePalm1", "TreePalm2", "TreePalm03", "TreePalm04", "TreePalm1short", "TreePalm2short"]
ROCKS = ["Rocks1Brown", "Rocks2Brown", "Rocks3Brown", "RockClusterSmall01", "RockClusterMedium01", "Rocks2", "Rocks3"]
WRECK = "BurntCarHulk"
DEBRIS = ["BurntRubble01", "BurntRubble02", "CementChunks01", "CementChunks02", "Tire", "Tire02", "55GallonDrum"]
RUBBLE = ["MoundRubble", "MoundRubble", "RubbleMound", "CementChunks01", "CementChunks02", "BurntRubble01", "Rocks1Brown"]
BEACH_CLUTTER = ["CargoNet", "CargoNet02", "Crate01", "Crate02", "Tire", "Barrel03", "RailTie", "BigWoodenBarrels",
                 "55GallonDrum"]
OIL_CLUTTER = ["55GallonDrum", "55GallonDrum", "Barrel03", "BigWoodenBarrels", "ElectricalTransformer", "Crate01"]
POLE = "OldWoodenTelephonePoll"
# What stops a building being placed (IMMOBILE, neither SHRUBBERY nor CLEARED_BY_BUILD): never in a base area or on Kharg.
BLOCKS_BUILDING = set(ROCKS) | {WRECK, "RubbleMound", "RockClusterLarge01"}
# Roads (Roads.ini types): each shore's road from the west base through its oil field to the east base, passing the
# derricks and the supply on the strait's side (the south town's slope reaches down to y 640); the tracks from each
# base to its shipyard and its beach.
SHORE_ROAD_TYPE = "DirtRoad"
TRACK_TYPE = "DirtRoadTracks2"
SHORE_ROADS = {
    "south": [(930, 830), (1150, 850), (1330, 852), (1500, 848), (1650, 832), (1750, 826), (1850, 832), (2000, 848),
              (2170, 852), (2350, 850), (2570, 830)],
    "north": [(930, 2680), (1150, 2690), (1330, 2695), (1500, 2700), (1650, 2718), (1750, 2725), (1850, 2718),
              (2000, 2700), (2170, 2695), (2350, 2690), (2570, 2680)],
}


def shore_of(y):
    return "north" if y > SIZE / 2 else "south"


def base_area_boxes(margin=0):
    boxes = []
    for number in sorted(STARTS):
        inner, _ = perimeters(number)
        boxes.append((min(x for x, _ in inner) - margin, min(y for _, y in inner) - margin,
                      max(x for x, _ in inner) + margin, max(y for _, y in inner) + margin))
    return boxes


def box_distance(x, y, box):
    x0, y0, x1, y1 = box
    return math.hypot(max(x0 - x, 0, x - x1), max(y0 - y, 0, y - y1))


def in_town_ground(x, y, grow=0):
    """On a town's plateau or its slope (grown by `grow`)."""
    for _, (cx, cy), _ in TOWNS:
        if abs(x - cx) < TOWN_HALF[0] + TOWN_FEATHER + grow and abs(y - cy) < TOWN_HALF[1] + TOWN_FEATHER + grow:
            return True
    return False


def dress_relief(x, y):
    """The dressing's roll added to the land (0..3 units and the dunes), 0 where flat ground is needed: near a coast,
    near a start, a derrick, a supply or a town; in a base area at most DRESS_BASE_ROLL of it (0..1.2 units, a footprint
    of a building stays far within AllowedHeightVariationForBuilding, 10), no dune."""
    weight = (min(abs(y - along(NORTH_COAST, x)), abs(y - along(SOUTH_COAST, x))) - 280) / 150
    for sx, sy in STARTS.values():
        weight = min(weight, (math.hypot(x - sx, y - sy) - DRESS_START_CLEAR - 40) / 150)
    for sx, sy in DERRICKS + SUPPLY_DOCKS + CONTESTED_SUPPLIES:
        weight = min(weight, (math.hypot(x - sx, y - sy) - 150) / 100)
    for _, (cx, cy), _ in TOWNS:
        outside = max(abs(x - cx) - TOWN_HALF[0] - TOWN_FEATHER, abs(y - cy) - TOWN_HALF[1] - TOWN_FEATHER)
        weight = min(weight, (outside - 20) / 100)
    weight = max(0.0, min(1.0, weight))
    if weight == 0 or along(SOUTH_COAST, x) < y < along(NORTH_COAST, x):
        return 0.0
    # In and next to a base area: a lighter roll, no dune.
    open_land = max(0.0, min(1.0, (min(box_distance(x, y, box) for box in base_area_boxes()) - 80) / 150))
    roll = 1.5 + 0.9 * math.sin(x / 83.0 + 1.1) * math.cos(y / 71.0 - 0.3) + 0.6 * math.sin((x - 2 * y) / 57.0)
    roll *= DRESS_BASE_ROLL + (1 - DRESS_BASE_ROLL) * open_land
    for dx, dy, length, width, height, angle in DUNES:
        u = (x - dx) * math.cos(angle) + (y - dy) * math.sin(angle)
        v = -(x - dx) * math.sin(angle) + (y - dy) * math.cos(angle)
        roll += open_land * height * math.exp(-(u / length) ** 2 - (v / width) ** 2)
    return weight * max(0.0, roll)


# Low dunes (x, y, half length, half width, height, angle; the wind from the north-west), on the open land between the
# south shore's oil field and its coast (the only open land of that size away from the bases, the oil and the towns).
DUNES = [(1330, 990, 170, 60, 4, -0.5), (2170, 990, 170, 60, 4, 0.5)]


def blob(chooser, center, radius, stretch=0.7, count=14):
    """An irregular patch around `center`, turned at random (the same every run)."""
    cx, cy = center
    turn = chooser.uniform(0, math.pi)
    phase1, phase2 = chooser.uniform(0, 6.3), chooser.uniform(0, 6.3)
    result = []
    for index in range(count):
        angle = 2 * math.pi * index / count
        bump = 1.0 + 0.18 * math.sin(3 * angle + phase1) + 0.1 * math.sin(5 * angle + phase2)
        u, v = radius * bump * math.cos(angle), radius * stretch * bump * math.sin(angle)
        result.append((cx + u * math.cos(turn) - v * math.sin(turn), cy + u * math.sin(turn) + v * math.cos(turn)))
    return result


def polyline(chooser, way, step=110, wobble=14):
    """Points every `step` units along a way, a little off the straight line (a road that follows the ground)."""
    result = [way[0]]
    for (x0, y0), (x1, y1) in zip(way, way[1:]):
        length = math.hypot(x1 - x0, y1 - y0)
        count = max(1, round(length / step))
        for index in range(1, count + 1):
            t = index / count
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            if index < count:
                x += chooser.uniform(-wobble, wobble) * (y1 - y0) / length
                y -= chooser.uniform(-wobble, wobble) * (x1 - x0) / length
            result.append((x, y))
    return result


def base_tracks(number):
    """From a start to the back of its shore's shipyard and to the top of its beach (start 120 units out)."""
    sx, sy = STARTS[number]
    west = sx < SIZE / 2
    north = sy > SIZE / 2
    shore = "north" if north else "south"
    name = [name for name, x, side in SHIPYARDS if side == shore and (x < SIZE / 2) == west][0]
    px, py, _ = shipyard_place(name, [x for n, x, _ in SHIPYARDS if n == name][0], shore)
    inland = 1 if north else -1
    tracks = []
    for tx, ty in ((px, py + inland * 80), beach(BEACH_X[name], shore)[1][:2]):
        angle = math.atan2(ty - sy, tx - sx)
        first = (sx + 120 * math.cos(angle), sy + 120 * math.sin(angle))
        middle = ((first[0] + tx) / 2 + 25 * math.sin(angle), (first[1] + ty) / 2 - 25 * math.cos(angle))
        tracks.append([first, middle, (tx, ty)])
    return tracks


def dressing():
    """The dressing: {"patches": [(polygon, texture)], "objects": [(template, x, y, angle)], "roads": [(type, points)],
    "kharg_patches": [...]}. Deterministic."""
    chooser = random.Random(DRESS_SEED)
    keep_clear = [(x, y, DRESS_START_SOFT) for x, y in STARTS.values()]
    for name, x, shore in SHIPYARDS:
        px, py, _ = shipyard_place(name, x, shore)
        keep_clear.append((px, py, 260))
        keep_clear.append((BEACH_X[name], along(NORTH_COAST if shore == "north" else SOUTH_COAST, BEACH_X[name]), 230))
    keep_clear += [(x, y, 130) for x, y in DERRICKS + SUPPLY_DOCKS + CONTESTED_SUPPLIES]
    boxes = base_area_boxes(60)
    objects = []
    patches = []

    def land(x, y, coast_margin=40):
        if not (40 <= x <= SIZE - 40 and 40 <= y <= SIZE - 40):
            return False
        return not along(SOUTH_COAST, x) - coast_margin < y < along(NORTH_COAST, x) + coast_margin

    def free(template, x, y, spacing=16, town=False):
        if not land(x, y) or (in_town_ground(x, y, 40) and not town):
            return False
        if any(math.hypot(x - cx, y - cy) < radius for cx, cy, radius in keep_clear):
            return False
        if template in BLOCKS_BUILDING and (any(x0 <= x <= x1 and y0 <= y <= y1 for x0, y0, x1, y1 in boxes) or any(
                math.hypot(x - sx, y - sy) < DRESS_START_CLEAR for sx, sy in STARTS.values())):
            return False
        return all(math.hypot(x - ox, y - oy) >= spacing for _, ox, oy, _ in objects)

    def put(template, x, y, spacing=16, town=False):
        if free(template, x, y, spacing, town):
            objects.append((template, x, y, chooser.uniform(0, 2 * math.pi)))
            return True
        return False

    def clump(templates, center, count, spread, spacing=16, town=False):
        cx, cy = center
        placed = 0
        for _ in range(count * 6):
            if placed == count:
                break
            angle, distance = chooser.uniform(0, 2 * math.pi), spread * math.sqrt(chooser.random())
            placed += put(chooser.choice(templates), cx + distance * math.cos(angle), cy + distance * math.sin(angle),
                          spacing, town)
        return placed

    def open_spot(region, test, tries=200):
        x0, y0, x1, y1 = region
        for _ in range(tries):
            x, y = chooser.uniform(x0, x1), chooser.uniform(y0, y1)
            if test(x, y):
                return x, y
        return None

    # 1. Texture patches over both shores (also over the base areas: only the look changes), on a jittered grid.
    for gx in range(-60, SIZE + 100, 250):
        for gy in range(-60, SIZE + 100, 250):
            x, y = gx + chooser.uniform(-100, 100), gy + chooser.uniform(-100, 100)
            if not land(x, y, 90):
                continue
            shore = shore_of(y)
            patches.append((blob(chooser, (x, y), chooser.uniform(130, 300), chooser.uniform(0.45, 0.85)),
                            chooser.choice(DRESS_TEXTURES[shore])))

    # 2. Rock outcrops (twelve a shore, out of the base areas), rocky ground under them.
    for shore, region in (("north", (60, 2250, SIZE - 60, SIZE - 60)), ("south", (60, 60, SIZE - 60, 1300))):
        for _ in range(12):
            spot = open_spot(region, lambda x, y: free("Rocks1Brown", x, y, 120))
            if spot and clump(ROCKS, spot, chooser.randint(2, 5), 40, 14):
                patches.append((blob(chooser, spot, chooser.uniform(60, 95)), DRESS_ROCKY[shore]))

    # 3. Wrecks of earlier fights in the open middle of each shore (a burnt car, debris, a burnt patch) and ruins of a
    # farmstead (rubble on packed earth).
    for shore, region in (("north", (1150, 2350, 2350, 3050)), ("south", (1150, 450, 2350, 1150))):
        for _ in range(3):
            spot = open_spot(region, lambda x, y: free(WRECK, x, y, 150))
            if spot and put(WRECK, spot[0], spot[1]):
                clump(DEBRIS, spot, chooser.randint(3, 5), 45, 12)
                patches.append((blob(chooser, spot, 55, 0.7), DRESS_BURNT))
        for _ in range(2):
            spot = open_spot((region[0] - 900, region[1], region[2] + 900, region[3]),
                             lambda x, y: free("RubbleMound", x, y, 150))
            if spot:
                patches.append((blob(chooser, spot, 80, 0.75, 8), DRESS_RUIN_GROUND))
                clump(RUBBLE, spot, chooser.randint(4, 6), 55, 16)

    # 4. The coasts: clutter every 250 units a little up from the water, two fishing camps a shore.
    for line, side in ((NORTH_COAST, 1), (SOUTH_COAST, -1)):
        for x in range(150, SIZE - 100, 250):
            cx = x + chooser.uniform(-60, 60)
            clump(BEACH_CLUTTER, (cx, along(line, cx) + side * chooser.uniform(70, 100)), chooser.randint(2, 4), 30, 12)
        for x in (1300, 2200):
            cx, cy = x, along(line, x) + side * 120
            if put("Tent", cx, cy, 20):
                for template, dx, dy in (("FirePit", 28, -side * 18), ("ClothesLine", -32, side * 10),
                                         ("CargoNet", 18, -side * 40), ("Crate02", -20, -side * 30)):
                    put(template, cx + dx, cy + dy, 12)
                clump(PALMS, (cx, cy + side * 50), 3, 60, 30)

    # 5. Oil field clutter by each derrick on the land (drums, barrels, a transformer), on the side away from the road.
    for x, y in DERRICKS[len(KHARG_DERRICKS):]:
        side = 1 if shore_of(y) == "north" else -1
        for index in range(4):
            angle = math.pi / 2 * side + chooser.uniform(-1.1, 1.1)
            distance = chooser.uniform(80, 110)
            template = OIL_CLUTTER[index % len(OIL_CLUTTER)] if index else "ElectricalTransformer"
            ox, oy = x + distance * math.cos(angle), y + distance * math.sin(angle)
            # Inside the derrick's keep-clear circle on purpose (its own clutter): only the land and the spacing.
            if land(ox, oy) and all(math.hypot(ox - px, oy - py) >= 14 for _, px, py, _ in objects):
                objects.append((template, ox, oy, chooser.uniform(0, 2 * math.pi)))

    # 6. A power line along each shore road (a pole every other way point, 35 units to the strait's side).
    for shore, way in SHORE_ROADS.items():
        side = -1 if shore == "north" else 1
        for index, (x, y) in enumerate(way[1:-1]):
            if index % 2 == 0:
                put(POLE, x, y + side * 35, 20)

    # 7. The towns: market stalls and a wagon along the front of the plateau, washing lines behind the houses, palms,
    # shrubs and a few rocks on the slopes, poles along the road down. Not on the square, the streets or the road.
    town_spots = [("MarketVender02", -150, -150), ("CanvasSunShader", -95, -155), ("SidewalkCafeSet", 95, -150),
                  ("OldWoodenWagon", 155, -150), ("BigWoodenBarrels", -45, -125), ("Crate02", 45, -125),
                  ("ClothesLine", -110, 172), ("ClothesLine", 110, 172), ("TreePalm2short", -200, -170),
                  ("TreePalm1short", 205, -168), ("TreePalm03", -260, 175), ("TreePalm04", 262, 175)]
    for town in TOWNS:
        _, (cx, cy), inland = town
        for template, lx, ly in town_spots:
            wx, wy = town_point(town, lx, ly)
            objects.append((template, wx, wy, math.pi / 2 * inland if template != "ClothesLine" else 0.0))
        for ly in (-240, -320, -400, -470):
            wx, wy = town_point(town, 30, ly)
            put(POLE, wx, wy, 20, town=True)
        slope = (cx - TOWN_HALF[0] - TOWN_FEATHER, cy - TOWN_HALF[1] - TOWN_FEATHER,
                 cx + TOWN_HALF[0] + TOWN_FEATHER, cy + TOWN_HALF[1] + TOWN_FEATHER)

        def on_slope(x, y, town=town):
            lx, ly = x - town[1][0], (y - town[1][1]) * town[2]
            on_top = abs(lx) < TOWN_HALF[0] + 20 and abs(ly) < TOWN_HALF[1] + 20
            on_road = abs(lx) < 60 and ly < 0
            return not on_top and not on_road
        for _ in range(9):
            spot = open_spot(slope, on_slope)
            if spot:
                clump(SHRUBS[shore_of(cy)], spot, chooser.randint(2, 4), 45, 18, town=True)
        for _ in range(3):
            spot = open_spot(slope, on_slope)
            if spot:
                clump(ROCKS, spot, 2, 30, 14, town=True)

    # 8. Kharg: palms round its rim, oil clutter by its derricks (only what a building removes), packed earth between
    # them; not on its two beaches (the ramps north and south).
    kx, ky = KHARG
    rx, ry = KHARG_RADII
    kharg_patches = [(blob(chooser, ((ax + bx) / 2, (ay + by) / 2), 70, 0.6), chooser.choice(DRESS_KHARG_GROUND))
                     for (ax, ay), (bx, by) in zip(KHARG_DERRICKS, KHARG_DERRICKS[1:] + KHARG_DERRICKS[:1])]

    def on_kharg(x, y, shrink):
        if ((x - kx) / (rx - shrink)) ** 2 + ((y - ky) / (ry - shrink)) ** 2 > 1:
            return False
        if abs(x - kx) < 110 and abs(y - ky) > 70:
            return False  # a beach
        return all(math.hypot(x - ox, y - oy) >= 22 for _, ox, oy, _ in objects)
    for index in range(16):
        angle = 2 * math.pi * index / 16 + chooser.uniform(-0.12, 0.12)
        x, y = kx + (rx - 40) * math.cos(angle), ky + (ry - 35) * math.sin(angle)
        if on_kharg(x, y, 25):
            objects.append((chooser.choice(PALMS), x, y, chooser.uniform(0, 2 * math.pi)))
    for dx, dy in KHARG_DERRICKS:
        for index in range(4):
            angle = chooser.uniform(0, 2 * math.pi)
            x, y = dx + chooser.uniform(70, 95) * math.cos(angle), dy + chooser.uniform(70, 95) * math.sin(angle)
            if on_kharg(x, y, 45):
                objects.append((OIL_CLUTTER[index % len(OIL_CLUTTER)] if index else "ElectricalTransformer", x, y,
                                chooser.uniform(0, 2 * math.pi)))

    # 9. Last, the shrub clumps on a jittered grid, a scrubby ground under some.
    for gx in range(80, SIZE, 230):
        for gy in range(80, SIZE, 230):
            if chooser.random() > 0.7:
                continue
            x, y = gx + chooser.uniform(-110, 110), gy + chooser.uniform(-110, 110)
            if not free("DesertShrub01", x, y, 40):
                continue
            shore = shore_of(y)
            if clump(SHRUBS[shore], (x, y), chooser.randint(3, 6), 70) and chooser.random() < 0.4:
                patches.append((blob(chooser, (x, y), chooser.uniform(70, 110)), DRESS_SCRUB[shore]))

    # 10. Round each start (EA: 20-70 objects within 400 of a start, nearly all shrubs): small shrub clumps and a pair
    # of palms between DRESS_START_SOFT and the base area's middle, all removed by a building placed over them.
    for sx, sy in STARTS.values():
        shrubs = SHRUBS[shore_of(sy)]
        for index in range(9):
            angle = 2 * math.pi * index / 9 + chooser.uniform(-0.25, 0.25)
            distance = chooser.uniform(DRESS_START_SOFT + 20, 430)
            clump(shrubs, (sx + distance * math.cos(angle), sy + distance * math.sin(angle)), chooser.randint(2, 4), 40)
        angle = chooser.uniform(0, 2 * math.pi)
        clump(PALMS, (sx + 330 * math.cos(angle), sy + 330 * math.sin(angle)), 2, 40, 30)

    # 11. Palm groves along the coasts (four a shore), and an oasis a shore (palms, scrub, a garden well).
    for shore, line, side in (("north", NORTH_COAST, 1), ("south", SOUTH_COAST, -1)):
        for _ in range(4):
            x = chooser.uniform(150, SIZE - 150)
            y = along(line, x) + side * chooser.uniform(110, 230)
            clump(PALMS, (x, y), chooser.randint(4, 7), 90, 30)
    for center in ((2290, 2900), (1180, 960)):
        if clump(PALMS, center, 7, 80, 28):
            clump(SHRUBS[shore_of(center[1])], center, 5, 110)
            put("GardenWell", center[0] + 20, center[1] - 15)
            patches.append((blob(chooser, center, 120, 0.8), "SandLargeType4Grassy"))

    # 12. Roads: each shore road, and each base's two tracks.
    roads = [(SHORE_ROAD_TYPE, polyline(chooser, way)) for way in SHORE_ROADS.values()]
    for number in sorted(STARTS):
        roads += [(TRACK_TYPE, polyline(chooser, track, 90, 8)) for track in base_tracks(number)]
    return {"patches": patches, "kharg_patches": kharg_patches, "objects": objects, "roads": roads}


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


def smoothstep(value):
    value = max(0.0, min(1.0, value))
    return value * value * (3 - 2 * value)


def natural_beach(agent, low, high):
    """A beach from `low` (x, y, z: in the water) up to `high` (the same x, on the land): the ramp's slope over
    BEACH_WIDTH, and on each side a shoulder BEACH_SHOULDER wide where the ground goes back to what the coast had there
    (read sample by sample), so the beach has no sheer sides and the coast line bends into it. One terrain.heights call,
    every value a multiple of the game's height step (0.625)."""
    x, y0, z0 = low
    _, y1, z1 = high
    half = BEACH_WIDTH / 2
    left = int(math.floor((x - half - BEACH_SHOULDER) / SAMPLE)) * SAMPLE
    right = int(math.ceil((x + half + BEACH_SHOULDER) / SAMPLE)) * SAMPLE
    bottom = int(math.floor(min(y0, y1) / SAMPLE)) * SAMPLE
    top = int(math.ceil(max(y0, y1) / SAMPLE)) * SAMPLE
    columns = (right - left) // SAMPLE + 1
    rows = (top - bottom) // SAMPLE + 1
    # The coast's ground under the whole edit, read before it (one GET a sample, several at a time).
    grounds = iter(answer["point"]["ground_height"] for answer in agent.get_many(
        ["/map/terrain/at?x=%d&y=%d" % (left + column * SAMPLE, bottom + row * SAMPLE)
         for row in range(rows) for column in range(columns)]))
    values = []
    for row in range(rows):
        y = bottom + row * SAMPLE
        along_ramp = max(0.0, min(1.0, (y - y0) / (y1 - y0)))
        ramp = z0 + (z1 - z0) * along_ramp
        for column in range(columns):
            px = left + column * SAMPLE
            ground = next(grounds)
            weight = smoothstep((abs(px - x) - half) / BEACH_SHOULDER)
            # The end rows keep the coast's ground (the ramp meets it there), so the edit has no edge of its own.
            ends = min(along_ramp, 1.0 - along_ramp) * (abs(y1 - y0) / SAMPLE)
            if ends < 1.0:
                weight = max(weight, 1.0 - ends)
            values.append(round((ramp * (1 - weight) + ground * weight) / 0.625) * 0.625)
    agent.command("terrain.heights", "%d,%d" % (left, bottom), str(SAMPLE), str(columns), str(rows),
                  ",".join("%g" % value for value in values))


def beach_sand(x, edge, direction, depth=85, half_width=BEACH_WIDTH / 2 + BEACH_SHOULDER * 0.5):
    """The beach's light sand: a rounded, slightly irregular patch over the ramp and its shoulders, from just off the
    water's edge `edge` inland (`direction`) to the top of the ramp (not a rectangle: the game blends a texture's edge
    cell by cell, so a rectangle stays one on screen)."""
    return ellipse((x, edge + direction * (depth - 20)), (half_width, depth), count=20)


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
    dress = dressing()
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
        natural_beach(agent, *beach(BEACH_X[name], shore))
    for low, high in kharg_beaches():
        natural_beach(agent, low, high)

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
    # The dressing's patches (the textures EA breaks its plains with), before the coasts, beaches, derricks and towns.
    for polygon, texture in dress["patches"]:
        agent.command("terrain.paint", "polygon:" + points(polygon), texture)
    agent.command("terrain.paint", "polygon:" + points(sea_polygon(shift=40)), "SandType3wet")
    agent.command("terrain.paint", "polygon:" + points(sea_polygon(shift=-90, wobble=25)), "SandMediumType9blue2")
    agent.command("terrain.paint", "path:60;" + points(coast(NORTH_COAST, 20, -300, 3800)), "CliffLargeType9")
    agent.command("terrain.paint", "path:60;" + points(coast(SOUTH_COAST, -20, -300, 3800)), "CliffLargeType9")
    agent.command("terrain.paint", "polygon:" + points(ellipse(KHARG, KHARG_RADII, grow=20)), "CliffLargeType9")
    agent.command("terrain.paint", "polygon:" + points(ellipse(KHARG, KHARG_RADII, grow=-25)), "SandMediumType7")
    for polygon, texture in dress["kharg_patches"]:
        agent.command("terrain.paint", "polygon:" + points(polygon), texture)
    for x, y, radius, height in HILLS:
        if height >= 14:
            agent.command("terrain.paint", "polygon:" + points(ellipse((x, y), (radius * 0.75, radius * 0.6), count=12)),
                          "RocksType6")
    for name, _, shore in SHIPYARDS:
        x = BEACH_X[name]
        edge = along(NORTH_COAST if shore == "north" else SOUTH_COAST, x)
        agent.command("terrain.paint", "polygon:" + points(beach_sand(x, edge, 1 if shore == "north" else -1)),
                      "SandMediumType13b")
    # Kharg's: smaller (the island is 340 across), from where its ramps leave the water (190 from its centre).
    kx, ky = KHARG
    for edge, direction in ((ky + 190, -1), (ky - 190, 1)):
        agent.command("terrain.paint", "polygon:" + points(beach_sand(kx, edge, direction, 55, BEACH_WIDTH / 2 + 40)),
                      "SandMediumType13b")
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
    agent.command("map.ini.set", map_ini_text(test_scripts))
    for label, text in strings(os.path.join(SHIPYARD, "map.str")) + strings(os.path.join(HERE, "map.str")):
        agent.command("map.str.set", label, text)
    # (16/12/2026) The author and description the map dialog shows under the preview (end_map::MapStringLabels), only
    # in this map: the test maps that share map.str (Tests/replays/generated-maps.json) stay as they are.
    for label, text in strings(os.path.join(HERE, "about.str")):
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
    for template, x, y, angle in dress["objects"]:
        agent.command("map.place", template, "%d" % x, "%d" % y, "%.3f" % angle, team)
    agent.command("selection.set", "")
    # The roads: WorldBuilder's road tool, two right clicks a segment; segments that share an end are joined by the game.
    for road_type, way in dress["roads"]:
        agent.command("placement.road", road_type)
        for (ax, ay), (bx, by) in zip(way, way[1:]):
            agent.command("map.click_right", "%d" % ax, "%d" % ay, "")
            agent.command("map.click_right", "%d" % bx, "%d" % by, "")
    agent.command("placement.object")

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
        import_test_scripts(agent, work, test_scripts)

    # 10. Checks on what the editor holds, then save.
    return save_checked(agent, user_maps, team)


def map_ini_text(test_scripts=None):
    """The map's INI: the shipyard's and its ships' objects. (11/12/2026) A test copy may change objects for its test:
    <test scripts>.ini next to the scripts' file is added after the map's INI (an Object block of the same name changes
    that object, AddModule adds to it)."""
    with open(os.path.join(SHIPYARD, "map.ini"), encoding="utf-8") as source:
        map_ini = source.read()
    test_ini = os.path.splitext(test_scripts)[0] + ".ini" if test_scripts else None
    if test_ini and os.path.exists(test_ini):
        with open(test_ini, encoding="utf-8") as source:
            map_ini += "\n" + source.read()
    return map_ini


def import_test_scripts(agent, work, test_scripts):
    """A test copy's scripts (add_map_scripts.py's form), imported for the civilian player."""
    with open(test_scripts, encoding="utf-8") as source:
        test_spec = {"sideGroups": [{"side": "PlyrCivilian", "group": "Test", "scripts": json.load(source)}]}
    test_spec_path = os.path.join(work, "test-scripts.json")
    with open(test_spec_path, "w", encoding="utf-8") as out:
        json.dump(test_spec, out)
    test_scb = os.path.join(work, "test-scripts.scb")
    subprocess.run([sys.executable, "-I", ADD_MAP_SCRIPTS, "--scb", test_spec_path, test_scb], check=True)
    agent.command("scripts.import", test_scb)


def save_checked(agent, user_maps, team):
    """Checks on what the editor holds (the shipyards and derricks, all the neutral player's), then saves the map as
    <user_maps>/<NAME>/<NAME>.endmap."""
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


def test_copy(agent, base_path, user_maps, work, test_scripts):
    """The test copy `build` makes with `test_scripts`, from the map `build` saved without them: the same file, byte
    for byte (compared for every test copy of run-hormuz-map-tests-macos.sh on 19/12/2026). The map opened again, its
    INI with <test scripts>.ini (when there is one), the test scripts imported after the computer players' (as `build`
    does), saved as <user_maps>/<NAME>/<NAME>.endmap."""
    agent.command("map.open", base_path)
    test_ini = os.path.splitext(test_scripts)[0] + ".ini"
    if os.path.exists(test_ini):
        agent.command("map.ini.set", map_ini_text(test_scripts))
    import_test_scripts(agent, work, test_scripts)
    return save_checked(agent, user_maps, neutral_team(agent))


def copy_arguments(argv):
    """The arguments without the --copy <user Maps folder> <test scripts.json> triples, and the triples as (folder,
    scripts)."""
    arguments, copies = [], []
    index = 0
    while index < len(argv):
        if argv[index] == "--copy" and index + 2 < len(argv):
            copies.append((os.path.abspath(argv[index + 1]), os.path.abspath(argv[index + 2])))
            index += 3
        else:
            arguments.append(argv[index])
            index += 1
    return arguments, copies


def main(argv):
    # --copy <user Maps folder> <test scripts.json>, any number of times after the map's own arguments: one editor
    # session makes the map once and then each test copy from it (test_copy), instead of one session per copy.
    argv, copies = copy_arguments(argv)
    if len(argv) not in (5, 6) or (copies and len(argv) == 6):
        sys.stderr.write(__doc__)
        return 2
    cli, zh_data, generals_data, user_maps = argv[1], argv[2], argv[3], os.path.abspath(argv[4])
    os.makedirs(user_maps, exist_ok=True)
    work = tempfile.mkdtemp(prefix="hormuz-map-")
    port = free_port()
    server = subprocess.Popen([cli, zh_data, "--base", generals_data, "--db", os.path.join(work, "store.sqlite"),
                               # An official map of EndMaps.big: saved under its own name (the apps refuse that name).
                               "--build-official-maps", "--serve", str(port)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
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
        for copy_maps, test_scripts in copies:
            os.makedirs(copy_maps, exist_ok=True)
            print("saved %s" % test_copy(agent, path, copy_maps, work, test_scripts))
    finally:
        server.terminate()
        server.wait()
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
