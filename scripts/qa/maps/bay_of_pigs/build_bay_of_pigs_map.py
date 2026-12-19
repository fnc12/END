#!/usr/bin/env python3
"""Build the skirmish map "Bay of Pigs" (6 players) from nothing, through the END Editor's agent server only.

    build_bay_of_pigs_map.py <end-editor-cli> <Zero Hour data> <Generals data> <user Maps folder> [<test scripts.json>]
    build_bay_of_pigs_map.py <end-editor-cli> <Zero Hour data> <Generals data> <user Maps folder> [--copy <user Maps folder> <test scripts.json>]...

The same workflow as ../hormuz/build_hormuz_map.py (its agent client and helpers are reused): `end-editor-cli --serve`
with a throwaway store, agent commands only, the map written as <user Maps folder>/Bay of Pigs/Bay of Pigs.endmap
("Bay of Pigs (6)" in the skirmish list). With <test scripts.json> a test copy is made (the scripts imported for the
civilian player); with --copy the map is made and then each test copy from it in the same editor session. Nothing
of the game is written into the repository. Exit code 0 when saved.

Version 2 (the owner's feedback, 13/12/2026: "make the city really like the Bay of Pigs map"): the layout follows Red
Alert 2 Yuri's Revenge's "Bay of Pigs" itself, traced by hand into the tables below (rectangles of RA2 cells, not the
map's file): one island along a long central spine, two halves of three bases each (a base on a big lobe at each end
of the spine and two on side lobes), joined through a narrow middle; six raised urban plateaus (a big one in each half
on the spine, two smaller ones beside it), with water channels and inlets reaching deep into the island between the
lobes and the plateaus; ramps up to the plateaus where RA2 has them; civilian buildings along the roads from each base
to the middle; the middle strip with monuments, the two airports (Zero Hour has none: two Tech Reinforcement Pads, free
reinforcements as RA2's paratroopers) and four bunkers (CivilianBunker01); oil derricks where RA2 has them. Adapted to
Generals: a Generals base needs more room than an RA2 one (a building is about the size of RA2's, but the computer's base
area is a disk of 450 or more round the start), so the base lobes are larger than RA2's (the side lobes 12 cells
further out to sea, the end lobes 11); the middle (the neck) is wider, for a shipyard on each side; the plateau tops
are dense city blocks with streets (RA2's are mostly empty). The tables describe one quarter (RA2's top-left: x 136 or
less, y 142 or less) and are mirrored to the other three (RA2's map is close to symmetric both ways; ours is exactly).

The game's mechanics kept from version 1: oil at a FIXED $200 a deposit (bay_of_pigs.etg; no tension, no price
change, so no income display on screen); static capturable tech shipyards (../shipyard/map.ini: a Barracks needed, only the transport without a War
Factory); the computer players use ships (../shipyard/ai_additions.py, as on Hormuz); the sea all round the island, every
base reachable from the sea.

Scale and placement (every number is a PLACEHOLDER to be checked by the owner's playtest; balance is a guess):
- An RA2 cell is CELL (28) world units: a Command Center (140) is 5 cells, RA2's Construction Yard 4. The RA2 map is
  turned 45 degrees (Generals' x is RA2's x - y, its y RA2's -(x + y)) so that the island lies as on RA2's screen: the
  spine from the north-east to the south-west. The map is square, MARGIN of sea round the island's farthest points.
- Heights: land 30, sea bed 8, water 22, the plateaus 56 (26 above the land: a battleship cannot aim 10 above itself,
  so the plateau tops are safe from the sea), their sides cliffs except the ramps (26 over 70 or more: walkable).
  The coasts are steep but only 8 above the water, too little for the engine's cliff: an amphibious unit lands anywhere
  (as in RA2 and on Hormuz).
- Derricks: 26, as RA2: three on each end lobe, two on each side lobe and one on the side plateau next to it, four on
  each big plateau. At Zero Hour's $200 every 12 s and a $1000 capture bonus that is a lot of money (RA2's derricks
  paid less); the owner's playtest decides whether to remove some.
- Tech shipyards: eight. One on each base lobe's outer coast (inside its base area, like Hormuz's), two on the middle
  neck, one on each side, facing the two big central bays (contested).
- A supply dock in each base (the start money; RA2's map has no ore, oil is the economy).

Coordinates: `layout` points are RA2 cells (x right, y down on RA2's grid, a cell's centre at +0.5); world points are
units from the playable area's south-west corner, +y north (as map.place and the radar).
"""
import json
import math
import os
import random
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import time
import urllib.error

HERE = os.path.dirname(os.path.abspath(__file__))
HORMUZ = os.path.join(HERE, "..", "hormuz")
SHIPYARD = os.path.join(HERE, "..", "shipyard")
ADD_MAP_SCRIPTS = os.path.join(HERE, "..", "add_map_scripts.py")
sys.path.insert(0, HORMUZ)
import build_hormuz_map as hormuz  # noqa: E402  (the agent client and the map.str reader)

NAME = "Bay of Pigs"
CELL = 28.0  # world units per RA2 cell
HALF_DIAGONAL = CELL / math.sqrt(2)  # a cell step along RA2's x or y moves this far along the world's x and y
AXIS_X = 136.5  # the mirror lines (layout): x' = 2 * AXIS_X - x, y' = 2 * AXIS_Y - y
AXIS_Y = 143.0
MARGIN = 420  # the sea beyond the island's farthest points
BORDER_CELLS = 30
LAND = 30.0
SEA_BED = 8.0
WATER = 22.0
CLIFF = 20  # the coast's slope from the land down to the sea bed
WATER_EDGE = 7  # the water meets the coast this far out of the coast line (22 is 8/22 of the way down)
HEIGHT_STEP = 0.625  # the map's height unit
PLATEAU_HEIGHT = LAND + 26
PLATEAU_CLIFF = 12  # a plateau's side: 26 down in 12 units, a cliff
HANGAR_FROM_WATER = 112  # as on Hormuz (END-SHIPYARD-DESIGN.md 10.1)

# --- The layout: one quarter (RA2's top-left), inclusive cell rectangles (x0, y0, x1, y1). ---
LAND_RECTS = [
    (112, 39, 136, 60),   # the end lobe (RA2's top base), its outer part
    (108, 61, 136, 74),   # its inner part; the shipyard on its west coast
    (129, 75, 136, 84),   # its neck down to the city
    (116, 85, 136, 103),  # the central block round the big plateau
    (117, 104, 136, 133),
    (62, 88, 95, 128),    # the side lobe (RA2's left-top base)
    (96, 101, 106, 103),  # its wings and its neck to the central block
    (96, 104, 116, 112),
    (96, 113, 106, 115),
    (103, 120, 116, 133),  # under the side plateau
    (104, 134, 136, 135),  # the strip along the big central bay
    (120, 136, 136, 142),  # the middle neck (on both mirror lines: its four quarters make one block)
]
PLATEAU_RECTS = [
    (127, 97, 136, 119),  # the big plateau on the spine (mirrored: x 127-145)
    (103, 120, 117, 133),  # the side plateau
    (118, 130, 123, 133),
]
# Ramps (axis of the slope, the low end, the high end at the plateau's edge, the side range), continuous coordinates.
RAMPS = [
    ("x", 124.5, 127.0, 106.0, 111.0),  # the big plateau's west side
    ("y", 95.0, 97.0, 134.0, 136.5),    # its north side (with its mirror: x 134-139)
    ("x", 120.5, 118.0, 123.0, 127.0),  # the side plateau's east side
]
# The two kinds of base lobe; points are continuous layout coordinates of the quarter's lobe.
END_LOBE = {
    "start": (136.5, 57.5),
    "dock": (136.5, 49.5),
    "derricks": [(126.5, 43.5), (136.5, 42.5), (146.5, 43.5)],
    "shipyard": ((108.0, 68.0), (-1, 0)),  # the coast point and the sea's direction
    "seas": [(124.5, 30.0), (136.5, 30.0), (148.5, 30.0)],
    "inner": [(113, 40), (160, 40), (160, 61), (164, 61), (164, 74), (109, 74), (109, 61), (113, 61)],
    "outer": (99, 30, 174, 84),
    "coast": (136.5, 38.8),  # a point on the outer coast's slope
}
SIDE_LOBE = {
    "start": (79.5, 108.5),
    "dock": (79.5, 97.5),
    "derricks": [(66.5, 95.5), (66.5, 121.5)],
    "shipyard": ((62.0, 108.5), (-1, 0)),
    "seas": [(53.0, 96.5), (53.0, 108.5), (53.0, 120.5)],
    "inner": [(63, 89), (95, 89), (95, 128), (63, 128)],
    "outer": (53, 79, 105, 138),
    "coast": (61.8, 100.0),
}
# The bases, clockwise in the world from the north: the kind of lobe and its mirror (x, y): 1 the north (RA2's
# left-top), 2 the north-east end lobe, 3 the east, 4 the south, 5 the south-west end lobe, 6 the west.
BASES = {1: (SIDE_LOBE, 1, 1), 2: (END_LOBE, 1, 1), 3: (SIDE_LOBE, -1, 1), 4: (SIDE_LOBE, -1, -1),
         5: (END_LOBE, -1, -1), 6: (SIDE_LOBE, 1, -1)}
# The open water off the mouth of the bay between base n and the next one clockwise (n, layout point).
BAY_MOUTHS = {1: (90.0, 70.0), 2: (183.0, 70.0), 3: (221.0, 143.0), 4: (183.0, 216.0), 5: (90.0, 216.0),
              6: (52.0, 143.0)}
# The middle neck's shipyards (coast point, sea direction): on each side, facing a big central bay.
CITY_SHIPYARDS = [("ShipyardCity1", (120.0, 143.0), (-1, 0)), ("ShipyardCity2", (153.0, 143.0), (1, 0))]
# The Reinforcement Pads (RA2's two airports), point symmetric round the middle: (layout point, facing in layout
# degrees). Until 15/12/2026 both faced the same way.
PADS = [((129.0, 143.0), 90), ((144.0, 143.0), 270)]
PAD = "TechReinforcementPad"
# A Tech Hospital on each big central plateau (RA2 had an airfield-like tech building there): on the spine, facing its
# north ramp's street; point symmetric.
HOSPITAL = "TechHospital"
HOSPITAL_SPOTS = [((136.5, 104.0), 270), ((136.5, 182.0), 90)]
# RA2's four bunkers between the middle and the big plateaus, and one at the foot of each plateau's ramp (the
# quarter's, mirrored: the approaches to the derricks' plateaus; the owner, 15/12/2026: "those bunkers are very
# important"). Each stands on flat ground beside the ramp's mouth, off its road.
CENTRAL_BUNKERS = [(131.5, 128.5), (141.5, 128.5), (131.5, 157.5), (141.5, 157.5)]
RAMP_BUNKERS = [
    (123.8, 112.9),  # the big plateau's west ramp (y 106-111), on the side towards the middle
    (132.0, 93.4),  # its north ramp (x 134-139), beside the spine road (its mirror on the other side)
    (123.8, 121.4),  # the side plateau's east ramp (y 123-127), across the west road
]
# Derricks off the lobes (the quarter): the side plateau's, the big plateau's two (mirrored: four).
PLATEAU_DERRICKS = [(115.5, 121.5), (131.5, 112.5), (131.5, 115.5)]
# The middle's monuments (RA2's flags and statues) and water towers, the quarter.
MONUMENTS = [("StatueRoman", 124.5, 123.5), ("StatueAngel", 130.5, 123.5), ("StatueLenin", 136.5, 123.5),
             ("StatueAngel", 136.5, 131.5), ("StatueRoman", 136.5, 137.5)]
# The very middle: a landmark on a paved square (until 15/12/2026 a fountain, which looked poor at this scale).
CENTREPIECE = (("GLAVictoryStatue",), (AXIS_X, AXIS_Y))
CENTREPIECE_RADIUS = 60
WATER_TOWERS = [(132.5, 138.5)]
# Civilian buildings in RA2's places (garrisonable stand-ins), the quarter: template, x, y, the direction its front faces
# (layout degrees: 0 +x, 90 +y). The rest of the city is made by rule (city_buildings()).
CIVILIAN_BUILDINGS = [
    ("GreekHouse1", 99.5, 103.5, 90), ("GreekHouse2", 99.5, 113.5, 270),  # RA2's houses on the side lobe's neck
    ("Shack", 110.5, 135.2, 0), ("FarmHouse", 125.6, 131.8, 90),
    ("AsianOffice02", 136.5, 114.0, 270),  # RA2's New York tower on the big plateau
]
LANDMARK_RADIUS = {"GreekHouse1": 45, "GreekHouse2": 50, "Shack": 25, "FarmHouse": 40, "AsianOffice02": 45}
# Roads (the quarter, polylines, mirrored): the end lobe's down the spine and up the big plateau's north ramp; the west
# road round the plateau; the side lobe's up the big plateau's west ramp; the side plateau's spur up its ramp; the two
# lanes of the boulevard through the middle round the monuments. Each ends on a plateau's edge street (a junction).
MAIN_ROAD = "TwoLaneDark"
BOULEVARD = "TwoLaneDark"
PLATEAU_STREET = "TwoLaneOld2"
SIDEWALK = "Sidewalk2"
ROAD_WIDTHS = {"TwoLaneDark": 35.0, "TwoLaneOld2": 35.0, "FourLaneDark": 60.0, "Sidewalk2": 16.0}
ROADS = [
    (MAIN_ROAD, [(136.5, 62.0), (136.5, 97.6)]),
    (MAIN_ROAD, [(136.5, 88.5), (121.5, 88.5), (121.5, 126.0), (136.5, 126.0)]),
    (MAIN_ROAD, [(84.0, 108.5), (127.6, 108.5)]),
    (MAIN_ROAD, [(121.5, 125.0), (117.4, 125.0)]),
    (BOULEVARD, [(134.5, 126.0), (134.5, 143.0)]),
]
SIDEWALK_TRIM = 1.4  # cells a sidewalk stops short of a junction
FRONTAGE_STEP = 2.5  # cells between the buildings along a road
# The plateau tops' city blocks: lots PLATEAU_PITCH apart (cells), a lot PLATEAU_LOT wide, streets between.
PLATEAU_PITCH = 3.2
PLATEAU_LOT = 2.0
# Garrisonable buildings with a model of Zero Hour's own (template, radius, half depth; world units). Not EuroHighrise2:
# its model (only in the base game's W3D.big) is drawn unlit, too bright under the fog (the owner, 15/12/2026).
PLATEAU_BUILDINGS = [
    ("CivilianHighrise01", 32, 18), ("AsianApartment01", 26, 18), ("AsianHotel01", 30, 20),
    ("StanApartment02", 32, 22), ("ChinaRetail02", 30, 20), ("MogadishuHouse05", 34, 25),
    ("StanSmallRetail02", 30, 20), ("StanRestaurant01", 30, 20), ("AsianOffice01", 33, 19),
    ("SovietBuilding", 40, 36), ("StanHotel01", 40, 29), ("MogadishuHighrise01", 38, 30),
]
LOW_CITY_BUILDINGS = [
    ("MogadishuHouse02", 36, 23), ("MogadishuHouse04", 40, 24), ("MogadishuSmallApartment", 26, 20),
    ("MogadishuShop01", 26, 20), ("StanConvenienceStore02", 26, 20), ("StanSmallRetail03", 26, 18),
    ("StanSmallRetail01", 26, 18), ("ChinaRetail02", 30, 20), ("StanApartment02", 32, 22),
    ("AsianRetailStore01", 26, 16), ("StanRestaurant01", 30, 20),
]
# Bibs: the concrete trays EA lays under some buildings (the same place and angle).
BIBS = {"StanApartment02": "StanApartment02Bib", "CivilianHighrise01": "CivilianHighrise01Bib",
        "AsianApartment01": "AsianApartment01Bib", "MogadishuSmallApartment": "MogadishuSmallApartmentBib",
        "MogadishuShop01": "MogadishuShop01Bib", "StanConvenienceStore02": "StanConvenienceStore02Bib",
        "StanSmallRetail03": "StanSmallRetail03Bib", "MogadishuHouse02": "MogadishuHouse02Bib",
        "MogadishuHouse04": "MogadishuHouse04Bib", "AsianRetailStore01": "AsianRetailStore01Bib",
        "AsianOffice01": "AsianOffice01Bib", "SovietBuilding": "SovietBuildingBib", "StanHotel01": "StanHotel01Bib",
        "MogadishuHighrise01": "MogodishuHighrise01Bib", "TechHospital": "TechHospitalBib"}

# The ground's shape (world units): the land rolls a little, the plateaus' edges and coasts are irregular, the ramps
# have shoulders; the ground is levelled under every building (PAD_FEATHER round it).
LAND_ROLL = 3.5
LAND_DETAIL = 1.0
COAST_WOBBLE = 9.0
EDGE_WOBBLE = 18.0
CLIFF_SPREAD = 12.0
TOP_ROLL = 1.5
RAMP_SHOULDER = 1.0  # cells
PAD_FEATHER = 15.0

# Textures (EA's city maps, Astana (GLA04): the ground is a patchwork of grass, dirt and concrete, paved under the
# buildings, the cliffs EA's rock).
DEEP = "SandMediumType9blue2"
SHALLOW = "SandType3wet"
CLIFF_TEXTURE = "CliffLargeType9"
PLATEAU_CLIFF_TEXTURE = "CliffMediumType23"
GRASS = "GrassLargeType2"
GRASS_PATCHES = ["GrassMediumType29", "SandMediumType13grassy", "GrassMediumType27olive", "DirtMediumType12"]
CITY_BASE = "GrassMediumType33"
CITY_PATCHES = ["DirtMediumType5", "ConcreteType5", "SandMediumType7GrassyLight", "DirtMediumType2"]
LOT_GROUND = "ConcreteType4"
PLATEAU_TOP = "ConcreteType5"
PLATEAU_PATCHES = ["ConcreteType4", "DirtMediumType2", "AsphaltType2"]
PARK_GROUND = "GrassMediumType33"
PLAZA_GROUND = "CobblestoneType1"
DERRICK_PAD = "DirtMediumType8"
CITY_RECTS = [(116, 85, 136, 103), (117, 104, 136, 133), (104, 134, 136, 135), (120, 136, 136, 142)]
PLAZA = (125, 136, 136, 142)  # the middle neck's paved square (the quarter)

PALMS = ["TreePalm1", "TreePalm2", "TreePalm1short", "TreePalm2short", "TreePalm03", "TreePalm04"]
SHRUBS = ["Bush01", "Bush02", "Bush03", "Bush04", "Bush05", "Bush06", "Bush07", "TreeDogwood1", "TreeDogwood4"]
CITY_TREES = ["TreePalm1short", "TreePalm2short", "TreePalm03", "TreeDogwood3", "TreeDogwood1", "Bush02", "Bush05"]
STREET_PALMS = ["TreePalm1short", "TreePalm2short"]
STREET_THINGS = ["BusStop", "PhoneBooth", "FireHydrantRed", "MailBox", "TrashCanA", "Billboard01"]
CARS = ["CarSUV01", "CarCompact", "CarSport01", "CarEuroVan1"]
ROCKS = ["RocksG06", "RocksG07", "RocksG14"]
STREET_LAMP = "StreetLamp"


# --- Mirrors and the world. ---

def mirror_point(point, sx, sy):
    x, y = point
    return (x if sx > 0 else 2 * AXIS_X - x), (y if sy > 0 else 2 * AXIS_Y - y)


def mirrored_points(points):
    """The quarter's points and their three mirrors, those on a mirror line once."""
    result = []
    for point in points:
        for sx in (1, -1):
            for sy in (1, -1):
                mirrored = mirror_point(point, sx, sy)
                if all(abs(mirrored[0] - p[0]) > 0.3 or abs(mirrored[1] - p[1]) > 0.3 for p in result):
                    result.append(mirrored)
    return result


def continuous(rect):
    x0, y0, x1, y1 = rect
    return float(x0), float(y0), x1 + 1.0, y1 + 1.0


def mirror_rect(rect, sx, sy):
    x0, y0, x1, y1 = rect
    if sx < 0:
        x0, x1 = 2 * AXIS_X - x1, 2 * AXIS_X - x0
    if sy < 0:
        y0, y1 = 2 * AXIS_Y - y1, 2 * AXIS_Y - y0
    return x0, y0, x1, y1


def mirrored_rects(rects):
    result = []
    for rect in rects:
        for sx in (1, -1):
            for sy in (1, -1):
                mirrored = mirror_rect(continuous(rect), sx, sy)
                if mirrored not in result:
                    result.append(mirrored)
    return result


def mirror_ramp(ramp, sx, sy):
    axis, low, high, side0, side1 = ramp
    if axis == "x":
        if sx < 0:
            low, high = 2 * AXIS_X - low, 2 * AXIS_X - high
        if sy < 0:
            side0, side1 = 2 * AXIS_Y - side1, 2 * AXIS_Y - side0
    else:
        if sy < 0:
            low, high = 2 * AXIS_Y - low, 2 * AXIS_Y - high
        if sx < 0:
            side0, side1 = 2 * AXIS_X - side1, 2 * AXIS_X - side0
    return axis, low, high, side0, side1


ALL_LAND = mirrored_rects(LAND_RECTS)
ALL_PLATEAUS = mirrored_rects(PLATEAU_RECTS)
ALL_RAMPS = []
for _ramp in RAMPS:
    for _sx in (1, -1):
        for _sy in (1, -1):
            if mirror_ramp(_ramp, _sx, _sy) not in ALL_RAMPS:
                ALL_RAMPS.append(mirror_ramp(_ramp, _sx, _sy))


def _extent():
    corners = [(x, y) for x0, y0, x1, y1 in ALL_LAND for x in (x0, x1) for y in (y0, y1)]
    return max(abs((x - AXIS_X) - (y - AXIS_Y)) for x, y in corners) * HALF_DIAGONAL


SIZE = int(math.ceil((2 * _extent() + 2 * MARGIN) / 100.0)) * 100
CENTER = (SIZE / 2.0, SIZE / 2.0)


def world(point):
    """A layout point (RA2 cells) in world units."""
    p, q = point[0] - AXIS_X, point[1] - AXIS_Y
    return CENTER[0] + (p - q) * HALF_DIAGONAL, CENTER[1] - (p + q) * HALF_DIAGONAL


def layout(x, y):
    a = (x - CENTER[0]) / HALF_DIAGONAL
    b = -(y - CENTER[1]) / HALF_DIAGONAL
    return AXIS_X + (a + b) / 2, AXIS_Y + (b - a) / 2


def world_direction(direction):
    """A layout direction as a world unit vector."""
    dx, dy = direction
    wx, wy = dx - dy, -(dx + dy)
    length = math.hypot(wx, wy)
    return wx / length, wy / length


def world_angle(layout_degrees):
    """The world angle (radians) of a layout direction given in degrees (0 +x, 90 +y)."""
    wx, wy = world_direction((math.cos(math.radians(layout_degrees)), math.sin(math.radians(layout_degrees))))
    return math.atan2(wy, wx)


def rect_polygon(rect, grow=0.0):
    """A continuous layout rectangle, grown by `grow` cells, as world points."""
    x0, y0, x1, y1 = rect
    return [world(p) for p in ((x0 - grow, y0 - grow), (x1 + grow, y0 - grow), (x1 + grow, y1 + grow),
                               (x0 - grow, y1 + grow))]


# --- Signed distance to the coast (cells, negative on land): a chamfer transform of the land on a half-cell grid. ---

GRID_STEP = 0.5
GRID_X0, GRID_Y0, GRID_X1, GRID_Y1 = 40.0, 18.0, 233.0, 268.0
_SDF = None


def _chamfer(mask, width, height):
    infinity = 1e9
    root2 = math.sqrt(2)
    distance = [0.0 if value else infinity for value in mask]
    for y in range(height):
        row = y * width
        for x in range(width):
            index = row + x
            value = distance[index]
            if value == 0.0:
                continue
            if x > 0 and distance[index - 1] + 1 < value:
                value = distance[index - 1] + 1
            if y > 0:
                above = index - width
                if distance[above] + 1 < value:
                    value = distance[above] + 1
                if x > 0 and distance[above - 1] + root2 < value:
                    value = distance[above - 1] + root2
                if x < width - 1 and distance[above + 1] + root2 < value:
                    value = distance[above + 1] + root2
            distance[index] = value
    for y in range(height - 1, -1, -1):
        row = y * width
        for x in range(width - 1, -1, -1):
            index = row + x
            value = distance[index]
            if value == 0.0:
                continue
            if x < width - 1 and distance[index + 1] + 1 < value:
                value = distance[index + 1] + 1
            if y < height - 1:
                below = index + width
                if distance[below] + 1 < value:
                    value = distance[below] + 1
                if x < width - 1 and distance[below + 1] + root2 < value:
                    value = distance[below + 1] + root2
                if x > 0 and distance[below - 1] + root2 < value:
                    value = distance[below - 1] + root2
            distance[index] = value
    return distance


def _sdf_grid():
    global _SDF
    if _SDF is None:
        width = int((GRID_X1 - GRID_X0) / GRID_STEP)
        height = int((GRID_Y1 - GRID_Y0) / GRID_STEP)
        land = [False] * (width * height)
        for x0, y0, x1, y1 in ALL_LAND:
            for gy in range(int(round((y0 - GRID_Y0) / GRID_STEP)), int(round((y1 - GRID_Y0) / GRID_STEP))):
                for gx in range(int(round((x0 - GRID_X0) / GRID_STEP)), int(round((x1 - GRID_X0) / GRID_STEP))):
                    land[gy * width + gx] = True
        to_land = _chamfer(land, width, height)
        to_water = _chamfer([not value for value in land], width, height)
        values = [-(to_water[i] - 0.5) * GRID_STEP if land[i] else (to_land[i] - 0.5) * GRID_STEP
                  for i in range(width * height)]
        _SDF = (width, height, values)
    return _SDF


def land_sdf(cx, cy):
    """The signed distance (cells) of a layout point to the coast, negative on land (bilinear between samples)."""
    width, height, values = _sdf_grid()
    fx = (cx - GRID_X0) / GRID_STEP - 0.5
    fy = (cy - GRID_Y0) / GRID_STEP - 0.5
    ix, iy = int(math.floor(fx)), int(math.floor(fy))
    if ix < 0 or iy < 0 or ix >= width - 1 or iy >= height - 1:
        return 6.0  # the open sea
    tx, ty = fx - ix, fy - iy
    index = iy * width + ix
    return ((values[index] * (1 - tx) + values[index + 1] * tx) * (1 - ty) +
            (values[index + width] * (1 - tx) + values[index + width + 1] * tx) * ty)


def island_sdf(x, y):
    """The signed distance (world units) of a world point to the coast, negative on land."""
    return land_sdf(*layout(x, y)) * CELL


def is_land(cx, cy):
    return any(x0 <= cx < x1 and y0 <= cy < y1 for x0, y0, x1, y1 in ALL_LAND)


def rect_distance(rect, cx, cy):
    x0, y0, x1, y1 = rect
    return math.hypot(max(x0 - cx, 0.0, cx - x1), max(y0 - cy, 0.0, cy - y1))


def plateau_distance(cx, cy):
    """Cells from the nearest plateau top (0 on one)."""
    return min(rect_distance(rect, cx, cy) for rect in ALL_PLATEAUS)


def on_plateau(x, y, inset=0.0):
    """Whether a world point stands on a plateau's top, `inset` cells or more inside its edge."""
    cx, cy = layout(x, y)
    return any(x0 + inset <= cx <= x1 - inset and y0 + inset <= cy <= y1 - inset for x0, y0, x1, y1 in ALL_PLATEAUS)


# --- Gameplay spots (world points). ---

def base_point(number, point):
    kind, sx, sy = BASES[number]
    return world(mirror_point(point, sx, sy))


def starts():
    return {number: base_point(number, BASES[number][0]["start"]) for number in sorted(BASES)}


def derricks():
    spots = []
    for number in sorted(BASES):
        spots += [base_point(number, p) for p in BASES[number][0]["derricks"]]
    spots += [world(p) for p in mirrored_points(PLATEAU_DERRICKS)]
    return spots


def supply_docks():
    return [base_point(number, BASES[number][0]["dock"]) for number in sorted(BASES)]


def _shipyard_coasts():
    """(name, layout coast point, layout sea direction)."""
    spots = []
    for number in sorted(BASES):
        kind, sx, sy = BASES[number]
        (point, (dx, dy)) = kind["shipyard"]
        spots.append(("ShipyardBase%d" % number, mirror_point(point, sx, sy), (dx * sx, dy * sy)))
    spots += CITY_SHIPYARDS
    return spots


def shipyards():
    """(name, x, y, angle): the hangar HANGAR_FROM_WATER from the water's edge; the sea on its -x side."""
    result = []
    for name, point, direction in _shipyard_coasts():
        inland = (HANGAR_FROM_WATER - WATER_EDGE) / CELL
        hangar = world((point[0] - direction[0] * inland, point[1] - direction[1] * inland))
        wx, wy = world_direction(direction)
        result.append((name, hangar[0], hangar[1], math.atan2(-wy, -wx)))
    return result


def shipyard_spawn(name, distance=330):
    """The water point a new ship goes to (the shipyard's natural rally point, 330 out of the hangar)."""
    for shipyard, x, y, angle in shipyards():
        if shipyard == name:
            return x - distance * math.cos(angle), y - distance * math.sin(angle)
    raise KeyError(name)


def ring_next(number):
    """The base clockwise next to `number`."""
    return number % 6 + 1


def bay_mouth(number):
    """The open water off the mouth of the bay between base `number` and the next one clockwise."""
    return world(BAY_MOUTHS[number])


def sea_points(number):
    """Three water points off a base's lobe, beyond its outer coast (the middle one: the waypoint "Sea <n>")."""
    return [base_point(number, p) for p in BASES[number][0]["seas"]]


def in_base_region(number, x, y):
    """Whether a world point lies in a base's outer area (its lobe and the water round it)."""
    kind, sx, sy = BASES[number]
    region = mirror_rect(kind["outer"], sx, sy)
    cx, cy = layout(x, y)
    return region[0] <= cx <= region[2] and region[1] <= cy <= region[3]


def perimeters(number):
    """InnerPerimeter<n>: the base lobe inside its coast; OuterPerimeter<n>: the lobe and the water round it (the
    computer's stock scripts read them as [Skirmish]MyInnerPerimeter / ...Outer...)."""
    kind, sx, sy = BASES[number]
    inner = [base_point(number, p) for p in kind["inner"]]
    x0, y0, x1, y1 = mirror_rect(kind["outer"], sx, sy)
    outer = [world(p) for p in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
    return inner, outer


def plateau_main_rects():
    """The six plateaus' main tops (continuous layout rectangles): the two big ones on the spine (the quarter's half and
    its mirror across the spine as one), the four side ones."""
    x0, y0, x1, y1 = continuous(PLATEAU_RECTS[0])
    big = (x0, y0, 2 * AXIS_X - x0, y1)
    return [big, mirror_rect(big, 1, -1)] + [mirror_rect(continuous(PLATEAU_RECTS[1]), sx, sy)
                                             for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1))]


def plateau_goals():
    """A free point on each plateau's top, just above a ramp (for the walking checks)."""
    goals = {}
    for axis, low, high, side0, side1 in ALL_RAMPS:
        inward = 1.5 if high > low else -1.5
        point = (high + inward, (side0 + side1) / 2) if axis == "x" else ((side0 + side1) / 2, high + inward)
        for rect in plateau_main_rects():
            if rect not in goals and rect[0] <= point[0] <= rect[2] and rect[1] <= point[1] <= rect[3]:
                goals[rect] = world(point)
    return [goals[rect] for rect in plateau_main_rects()]


def city_square():
    return world((AXIS_X, AXIS_Y - 2.5))


# --- Noise (deterministic value noise: the ground is not levelled flat, the edges are not straight). ---

def _lattice(ix, iy, seed):
    value = (ix * 374761393 + iy * 668265263 + seed * 982451653) & 0xFFFFFFFF
    value = ((value ^ (value >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((value ^ (value >> 16)) & 0xFFFF) / 65535.0


def value_noise(x, y, scale, seed):
    """Smooth noise in [-1, 1] with features about `scale` world units wide."""
    fx, fy = x / scale, y / scale
    ix, iy = int(math.floor(fx)), int(math.floor(fy))
    tx, ty = fx - ix, fy - iy
    tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
    a = _lattice(ix, iy, seed) * (1 - tx) + _lattice(ix + 1, iy, seed) * tx
    b = _lattice(ix, iy + 1, seed) * (1 - tx) + _lattice(ix + 1, iy + 1, seed) * tx
    return (a * (1 - ty) + b * ty) * 2 - 1


def fractal_noise(x, y, scale, seed, octaves=3):
    total, amplitude, weight = 0.0, 1.0, 0.0
    for octave in range(octaves):
        total += value_noise(x, y, scale / (2 ** octave), seed + octave * 7) * amplitude
        weight += amplitude
        amplitude *= 0.5
    return total / weight


def mirrored_noise(x, y, scale, seed, octaves=3):
    """Noise that is the same in the four mirrored quarters (the map stays fair)."""
    cx, cy = layout(x, y)
    mx, my = AXIS_X - abs(cx - AXIS_X), AXIS_Y - abs(cy - AXIS_Y)
    return fractal_noise(mx * CELL, my * CELL, scale, seed, octaves)


# --- Heights. ---

def _ramp_height(cx, cy, land, top):
    """The height a ramp gives a layout point and whether the point is on the ramp itself (None away from the ramps):
    the slope inside its side range, and a shoulder (45 degrees, as EA's ramps cut into a cliff) RAMP_SHOULDER cells
    beyond its sides."""
    best = None
    for axis, low, high, side0, side1 in ALL_RAMPS:
        along, side = (cx, cy) if axis == "x" else (cy, cx)
        t = (along - low) / (high - low)
        if not 0.0 <= t <= 1.0:
            continue
        height = land + (top - land) * t
        outside = max(side0 - side, 0.0, side - side1)
        if outside > RAMP_SHOULDER:
            continue
        candidate = (height + outside * CELL, outside == 0.0)
        if best is None or candidate[1] > best[1] or (candidate[1] == best[1] and candidate[0] < best[0]):
            best = candidate
    return best


def natural_height(x, y):
    """The ground before the building pads: the land rolling gently, the coasts and the plateaus' edges irregular."""
    cx, cy = layout(x, y)
    roll = LAND_ROLL * mirrored_noise(x, y, 560, 11) + LAND_DETAIL * mirrored_noise(x, y, 130, 23, 2)
    land = LAND + roll
    distance = land_sdf(cx, cy) * CELL + COAST_WOBBLE * mirrored_noise(x, y, 170, 31, 2)
    if distance <= 0:
        height = land
    elif distance >= CLIFF:
        height = SEA_BED
    else:
        height = land - (land - SEA_BED) * distance / CLIFF
    if distance < CLIFF + 40 and 95 <= cx <= 178 and 90 <= cy <= 196:
        # A plateau: its edge pushed out by up to EDGE_WOBBLE (never into the top), its cliff 12 to 24 wide.
        edge = EDGE_WOBBLE * (0.5 + 0.5 * mirrored_noise(x, y, 150, 41, 2))
        width = PLATEAU_CLIFF + CLIFF_SPREAD * (0.5 + 0.5 * mirrored_noise(x, y, 230, 53, 2))
        top = PLATEAU_HEIGHT + TOP_ROLL * mirrored_noise(x, y, 320, 67, 2)
        above = max(plateau_distance(cx, cy) * CELL - edge, 0.0)
        if above < width:
            height = max(height, top - (top - land) * above / width)
        natural = height
        if distance <= 0:
            ramp = _ramp_height(cx, cy, land, top)
            if ramp is not None:
                height, inside = ramp
                if not inside:  # a shoulder: the cliff cut down towards the ramp, never below the land
                    height = max(land, min(natural, height))
    return height


def building_pads():
    """Where the ground is levelled under a building or a gameplay structure (world x, y, radius)."""
    pads = [(x, y, radius) for _, x, y, _, radius in city_buildings()]
    pads += [(x, y, 45) for x, y in bunkers()]
    pads += [(x, y, 70) for _, x, y, _ in pads_and_hospitals()]
    pads += [(x, y, 55) for x, y in derricks()]
    _, point = CENTREPIECE
    pads.append(world(point) + (CENTREPIECE_RADIUS,))
    return pads


def height_grid():
    x0 = y0 = -BORDER_CELLS * 10
    count = SIZE // 10 + 2 * BORDER_CELLS + 1
    values = [natural_height(x0 + column * 10, y0 + row * 10) for row in range(count) for column in range(count)]
    # Level the pads: the ground under each is its centre's height, feathered PAD_FEATHER beyond it.
    for px, py, radius in building_pads():
        level = natural_height(px, py)
        reach = radius + PAD_FEATHER
        for row in range(max(0, int((py - reach - y0) // 10)), min(count, int((py + reach - y0) // 10) + 2)):
            for column in range(max(0, int((px - reach - x0) // 10)), min(count, int((px + reach - x0) // 10) + 2)):
                distance = math.hypot(x0 + column * 10 - px, y0 + row * 10 - py)
                if distance >= reach:
                    continue
                weight = 1.0 if distance <= radius else 1.0 - (distance - radius) / PAD_FEATHER
                index = row * count + column
                values[index] = values[index] * (1 - weight) + level * weight
    values = [round(value / HEIGHT_STEP) * HEIGHT_STEP for value in values]
    return x0, y0, count, count, values


def ground_height(x, y):
    """The finished ground at a world point (the nearest sample of the height grid)."""
    global _HEIGHTS
    if _HEIGHTS is None:
        _HEIGHTS = height_grid()
    x0, y0, columns, rows, values = _HEIGHTS
    column = min(max(int(round((x - x0) / 10)), 0), columns - 1)
    row = min(max(int(round((y - y0) / 10)), 0), rows - 1)
    return values[row * columns + column]


_HEIGHTS = None


# --- Roads: one network of segments, split where they meet (the game joins segments that share an end). ---

def _segment_cut(a, b, c, d):
    """Where segment a-b meets c-d (the parameter along a-b), or None."""
    rx, ry = b[0] - a[0], b[1] - a[1]
    sx, sy = d[0] - c[0], d[1] - c[1]
    denominator = rx * sy - ry * sx
    if abs(denominator) < 1e-9:
        return None
    t = ((c[0] - a[0]) * sy - (c[1] - a[1]) * sx) / denominator
    u = ((c[0] - a[0]) * ry - (c[1] - a[1]) * rx) / denominator
    if -1e-6 <= t <= 1 + 1e-6 and -1e-6 <= u <= 1 + 1e-6:
        return min(max(t, 0.0), 1.0)
    return None


def _split_network(lines):
    """Polylines (road type, layout points) cut at every crossing and every end lying on another line: a list of
    (road type, a, b) segments in layout points (rounded to a 1/20 cell so that shared ends are equal)."""
    segments = [(kind, a, b) for kind, line in lines for a, b in zip(line, line[1:])]
    result = []
    for index, (kind, a, b) in enumerate(segments):
        cuts = {0.0, 1.0}
        for other, (_, c, d) in enumerate(segments):
            if other != index:
                t = _segment_cut(a, b, c, d)
                if t is not None:
                    cuts.add(round(t, 4))
        cuts = sorted(cuts)
        for t0, t1 in zip(cuts, cuts[1:]):
            if t1 - t0 < 1e-3:
                continue
            p = (round((a[0] + (b[0] - a[0]) * t0) * 20) / 20, round((a[1] + (b[1] - a[1]) * t0) * 20) / 20)
            q = (round((a[0] + (b[0] - a[0]) * t1) * 20) / 20, round((a[1] + (b[1] - a[1]) * t1) * 20) / 20)
            if p != q and (kind, p, q) not in result and (kind, q, p) not in result:
                result.append((kind, p, q))
    return result


def all_roads():
    """The main roads, mirrored (layout polylines)."""
    lines = []
    for kind, line in ROADS:
        for sx in (1, -1):
            for sy in (1, -1):
                mirrored = [mirror_point(p, sx, sy) for p in line]
                if (kind, mirrored) not in lines and (kind, mirrored[::-1]) not in lines:
                    lines.append((kind, mirrored))
    return lines


def _plateau_reserved():
    """Layout discs (x, y, radius) the plateau tops' streets and lots keep clear of."""
    reserved = [(layout(x, y), 1.6) for x, y in derricks()]
    reserved += [(layout(x, y), 2.6) for template, x, y, _ in pads_and_hospitals() if template == HOSPITAL]
    reserved += [(layout(x, y), 2.0) for template, x, y, _ in landmark_buildings()]
    return reserved


def _street_grid(rect):
    """A plateau top's street lines between its lots (layout), as grid nodes and the edges kept."""
    x0, y0, x1, y1 = rect
    middle = ((x0 + x1) / 2, (y0 + y1) / 2)
    xs = [middle[0] + (k + 0.5) * PLATEAU_PITCH for k in range(-6, 6)]
    ys = [middle[1] + (k + 0.5) * PLATEAU_PITCH for k in range(-6, 6)]
    # Interior streets far enough from the edge streets for a lot between them.
    xs = [x for x in xs if x0 + 0.6 + 2.6 < x < x1 - 0.6 - 2.6]
    ys = [y for y in ys if y0 + 0.6 + 2.6 < y < y1 - 0.6 - 2.6]
    xs = [x0 + 0.6] + xs + [x1 - 0.6]
    ys = [y0 + 0.6] + ys + [y1 - 0.6]
    return xs, ys


def plateau_streets():
    """The streets on the plateau tops (layout segments): a grid between the lots, without the edges that would run
    through a derrick, the hospital or a landmark building, and only where the top really is (the side plateaus'
    extensions are not part of it)."""
    reserved = _plateau_reserved()
    edges = []
    for rect in plateau_main_rects():
        xs, ys = _street_grid(rect)
        candidates = []
        for x in xs:
            candidates += [((x, a), (x, b)) for a, b in zip(ys, ys[1:])]
        for y in ys:
            candidates += [((a, y), (b, y)) for a, b in zip(xs, xs[1:])]
        for a, b in candidates:
            blocked = False
            for (px, py), radius in reserved:
                for step in range(11):
                    t = step / 10
                    if math.hypot(a[0] + (b[0] - a[0]) * t - px, a[1] + (b[1] - a[1]) * t - py) < radius:
                        blocked = True
            if not blocked:
                edges.append((a, b))
    return edges


def road_network():
    """Every road segment of the map: (road type, a, b) in layout points."""
    lines = all_roads()
    lines += [(PLATEAU_STREET, [a, b]) for a, b in plateau_streets()]
    return _split_network(lines)


def road_half_width(kind):
    return ROAD_WIDTHS[kind] / 2.0 / CELL


def distance_to_segment(point, a, b):
    px, py = point
    dx, dy = b[0] - a[0], b[1] - a[1]
    length = dx * dx + dy * dy
    t = 0.0 if length == 0 else min(max(((px - a[0]) * dx + (py - a[1]) * dy) / length, 0.0), 1.0)
    return math.hypot(px - a[0] - dx * t, py - a[1] - dy * t)


def road_clearance(point):
    """Cells from a layout point to the nearest road's edge (negative on a road)."""
    return min(distance_to_segment(point, a, b) - road_half_width(kind) for kind, a, b in road_network_cached())


_ROADS = None


def road_network_cached():
    global _ROADS
    if _ROADS is None:
        _ROADS = road_network()
    return _ROADS


def sidewalks():
    """Sidewalks along both sides of the main roads (not on the plateaus' streets, not up the ramps), cut short where
    another road meets: (a, b) in layout points."""
    network = road_network_cached()
    ends = {}
    for kind, a, b in network:
        for point in (a, b):
            ends[point] = ends.get(point, 0) + 1
    result = []
    for kind, a, b in network:
        if kind == PLATEAU_STREET:
            continue
        length = math.hypot(b[0] - a[0], b[1] - a[1])
        ux, uy = (b[0] - a[0]) / length, (b[1] - a[1]) / length
        trim_a = SIDEWALK_TRIM if ends[a] > 1 else 0.0
        trim_b = SIDEWALK_TRIM if ends[b] > 1 else 0.0
        if length - trim_a - trim_b < 1.0:
            continue
        offset = road_half_width(kind) + ROAD_WIDTHS[SIDEWALK] / 2.0 / CELL
        for side in (-1, 1):
            p = (a[0] + ux * trim_a - uy * offset * side, a[1] + uy * trim_a + ux * offset * side)
            q = (b[0] - ux * trim_b - uy * offset * side, b[1] - uy * trim_b + ux * offset * side)
            # Only on flat land: not over a ramp or a cliff, not into the sea.
            samples = [(p[0] + (q[0] - p[0]) * t / 8, p[1] + (q[1] - p[1]) * t / 8) for t in range(9)]
            if all(land_sdf(*s) < -0.6 and plateau_distance(*s) > 1.2 for s in samples):
                result.append((p, q))
    return result


# --- The city: gameplay structures, buildings by the roads and on the plateaus' lots, props. ---

def pads_and_hospitals():
    """The Reinforcement Pads (RA2's airports) and the Tech Hospitals: (template, x, y, angle), point symmetric
    round the map's middle (positions and facings)."""
    result = []
    for index, (point, facing) in enumerate(PADS):
        x, y = world(point)
        result.append((PAD, x, y, world_angle(facing)))
    for point, facing in HOSPITAL_SPOTS:
        x, y = world(point)
        result.append((HOSPITAL, x, y, world_angle(facing)))
    return result


def bunkers():
    """Every CivilianBunker01 (world points): RA2's four in the middle and one at the foot of each plateau's ramps."""
    return [world(p) for p in CENTRAL_BUNKERS] + [world(p) for p in mirrored_points(RAMP_BUNKERS)]


def landmark_buildings():
    """RA2's buildings in its places (template, x, y, angle; mirrored)."""
    result = []
    for template, x, y, facing in CIVILIAN_BUILDINGS:
        for sx in (1, -1):
            for sy in (1, -1):
                point = mirror_point((x, y), sx, sy)
                if any(abs(point[0] - layout(*p[1:3])[0]) < 0.3 and abs(point[1] - layout(*p[1:3])[1]) < 0.3
                       for p in result):
                    continue
                fx, fy = math.cos(math.radians(facing)) * sx, math.sin(math.radians(facing)) * sy
                wx, wy = world(point)
                result.append((template, wx, wy, world_angle(math.degrees(math.atan2(fy, fx)))))
    return result


def _reserved_world():
    """World discs (x, y, radius) no building or prop may cover."""
    reserved = [(x, y, 75) for x, y in derricks()]
    reserved += [(x, y, 60) for x, y in bunkers()]
    reserved += [(x, y, 110) for _, x, y, _ in pads_and_hospitals()]
    reserved += [(x, y, 250) for _, x, y, _ in shipyards()]
    reserved += [(x, y, 70) for x, y in supply_docks()]
    reserved += [(x, y, 45) for template, mx, my in MONUMENTS for x, y in map(world, mirrored_points([(mx, my)]))]
    reserved += [(x, y, 40) for x, y in map(world, mirrored_points(WATER_TOWERS))]
    _, point = CENTREPIECE
    reserved.append(world(point) + (CENTREPIECE_RADIUS + 40,))
    return reserved


def _prop_reserved_world():
    """World discs (x, y, radius) no prop may cover: the footprints of the gameplay structures with a margin (props
    may stand nearer than buildings: a tree or a lamp does not block a path, and EA's squares are full of them)."""
    reserved = [(x, y, 45) for x, y in derricks()]
    reserved += [(x, y, 35) for x, y in bunkers()]
    reserved += [(x, y, 55) for _, x, y, _ in pads_and_hospitals()]
    reserved += [(x, y, 140) for _, x, y, _ in shipyards()]
    reserved += [(x, y, 70) for x, y in supply_docks()]
    reserved += [(x, y, 20) for template, mx, my in MONUMENTS for x, y in map(world, mirrored_points([(mx, my)]))]
    reserved += [(x, y, 20) for x, y in map(world, mirrored_points(WATER_TOWERS))]
    reserved.append(world(CENTREPIECE[1]) + (25,))
    return reserved


def _ramp_zones():
    """Layout rectangles kept free at each ramp: its slope, its shoulders and 2.2 cells of the top and the foot."""
    result = []
    for axis, low, high, side0, side1 in ALL_RAMPS:
        direction = 1 if high > low else -1
        a, b = sorted((low - 1.6 * direction, high + 2.2 * direction))
        s0, s1 = side0 - RAMP_SHOULDER - 0.4, side1 + RAMP_SHOULDER + 0.4
        result.append((a, s0, b, s1) if axis == "x" else (s0, a, s1, b))
    return result


def _in_ramp_zone(cx, cy, grow=0.0):
    return any(x0 - grow <= cx <= x1 + grow and y0 - grow <= cy <= y1 + grow for x0, y0, x1, y1 in _ramp_zones())


def _in_inner_perimeter(x, y):
    cx, cy = layout(x, y)
    for number in BASES:
        kind, sx, sy = BASES[number]
        points = [mirror_point(p, sx, sy) for p in kind["inner"]]
        xs, ys = [p[0] for p in points], [p[1] for p in points]
        if min(xs) - 1 <= cx <= max(xs) + 1 and min(ys) - 1 <= cy <= max(ys) + 1:
            return True
    return False


def in_city(cx, cy, grow=0.0):
    return any(x0 - grow <= cx <= x1 + grow and y0 - grow <= cy <= y1 + grow for x0, y0, x1, y1 in mirrored_rects(CITY_RECTS))


def _building_fits(x, y, radius, placed, roads=True):
    cx, cy = layout(x, y)
    reach = radius / CELL
    if any(math.hypot(x - px, y - py) < radius + pr for px, py, pr in _reserved_world()):
        return False
    if any(math.hypot(x - px, y - py) < radius + pr + 12 for _, px, py, _, pr in placed):
        return False
    if _in_ramp_zone(cx, cy, reach):
        return False
    if roads and road_clearance((cx, cy)) < reach + 0.25:
        return False
    return True


def _frontage(chooser, placed):
    """Buildings along the main roads off the plateaus (outside the base areas): both sides, facing the road, set back
    behind the sidewalk. The quarter only, mirrored after (the map stays fair)."""
    result = []
    for kind, line in ROADS:
        for (ax, ay), (bx, by) in zip(line, line[1:]):
            length = math.hypot(bx - ax, by - ay)
            ux, uy = (bx - ax) / length, (by - ay) / length
            steps = int(length / FRONTAGE_STEP)
            for index in range(steps):
                t = (index + 0.5) * FRONTAGE_STEP
                for side in (-1, 1):
                    template, radius, depth = chooser.choice(LOW_CITY_BUILDINGS)
                    setback = road_half_width(kind) + ROAD_WIDTHS[SIDEWALK] / CELL + depth / CELL + 0.3
                    cx, cy = ax + ux * t - uy * setback * side, ay + uy * t + ux * setback * side
                    if cx > AXIS_X + 0.2 or cy > AXIS_Y + 0.2:
                        continue  # the quarter only
                    x, y = world((cx, cy))
                    if land_sdf(cx, cy) > -(radius / CELL + 1.2) or plateau_distance(cx, cy) < radius / CELL + 1.4:
                        continue
                    if _in_inner_perimeter(x, y) or chooser.random() < 0.18:
                        continue
                    if not _building_fits(x, y, radius, placed + result):
                        continue
                    facing = math.degrees(math.atan2(uy * side, -ux * side))  # towards the road
                    result.append((template, x, y, world_angle(facing), radius))
    return result


def _plateau_lots(chooser, placed):
    """The plateau tops' lots (the quarter's plateaus' lots, mirrored after): a building on most, a small park or a
    parking lot on some (lot kinds by chance, the same every run)."""
    buildings, parks, parkings = [], [], []
    lot = PLATEAU_LOT / 2
    reserved = _plateau_reserved()
    for rect in plateau_main_rects():
        x0, y0, x1, y1 = rect
        if (x0 + x1) / 2 > AXIS_X + 0.2 + 7 or (y0 + y1) / 2 > AXIS_Y:
            continue
        xs, ys = _street_grid(rect)
        for cx in [(a + b) / 2 for a, b in zip(xs, xs[1:])]:
            for cy in [(a + b) / 2 for a, b in zip(ys, ys[1:])]:
                if cx > AXIS_X + 0.2 or cy > AXIS_Y + 0.2:
                    continue
                if not any(r[0] + 0.5 + lot <= cx <= r[2] - 0.5 - lot and r[1] + 0.5 + lot <= cy <= r[3] - 0.5 - lot
                           for r in ALL_PLATEAUS):
                    continue
                if any(math.hypot(cx - px, cy - py) < radius + lot for (px, py), radius in reserved):
                    continue
                if _in_ramp_zone(cx, cy, lot):
                    continue
                x, y = world((cx, cy))
                roll = chooser.random()
                if roll < 0.14:
                    parks.append((cx, cy))
                elif roll < 0.24:
                    parkings.append((cx, cy))
                else:
                    template, radius, depth = chooser.choice(PLATEAU_BUILDINGS)
                    if _building_fits(x, y, radius, placed + buildings, roads=False):
                        buildings.append((template, x, y, world_angle(chooser.choice((0, 90, 180, 270))), radius))
                    else:
                        parks.append((cx, cy))
    return buildings, parks, parkings


def _mirror_placed(objects):
    """Objects of the quarter (template, x, y, angle, radius) and their three mirrors (angles mirrored too)."""
    result = []
    for template, x, y, angle, radius in objects:
        cx, cy = layout(x, y)
        fx, fy = layout(x + math.cos(angle), y + math.sin(angle))
        for sx in (1, -1):
            for sy in (1, -1):
                point = mirror_point((cx, cy), sx, sy)
                if any(abs(point[0] - layout(o[1], o[2])[0]) < 0.3 and abs(point[1] - layout(o[1], o[2])[1]) < 0.3
                       for o in result):
                    continue
                facing = mirror_point((fx, fy), sx, sy)
                wx, wy = world(point)
                tx, ty = world(facing)
                result.append((template, wx, wy, math.atan2(ty - wy, tx - wx), radius))
    return result


_CITY = None


def _city():
    global _CITY
    if _CITY is None:
        chooser = random.Random(1961)
        landmarks = [(t, x, y, a, LANDMARK_RADIUS.get(t, 30)) for t, x, y, a in landmark_buildings()]
        quarter = [o for o in landmarks if layout(o[1], o[2])[0] <= AXIS_X + 0.2 and layout(o[1], o[2])[1] <= AXIS_Y + 0.2]
        lots, parks, parkings = _plateau_lots(chooser, quarter)
        frontage = _frontage(chooser, quarter + lots)
        buildings = landmarks + _mirror_placed(lots + frontage)
        _CITY = (buildings, mirrored_points(parks), mirrored_points(parkings))
    return _CITY


def city_buildings():
    """Every civilian building: (template, x, y, angle, radius)."""
    return _city()[0]


def plateau_objects():
    """Everything placed on a plateau's top (template, x, y): buildings, derricks, the hospitals."""
    objects = [(t, x, y) for t, x, y, _, _ in city_buildings() if on_plateau(x, y, 0.5)]
    objects += [("TechOilDerrick", x, y) for x, y in derricks() if on_plateau(x, y, 0.5)]
    objects += [(t, x, y) for t, x, y, _ in pads_and_hospitals() if on_plateau(x, y, 0.5)]
    return objects


def _polyline_points(line, step):
    for (ax, ay), (bx, by) in zip(line, line[1:]):
        length = math.hypot(bx - ax, by - ay)
        count = max(1, int(length / step))
        for index in range(count + 1):
            t = index / count
            yield ax + (bx - ax) * t, ay + (by - ay) * t, (bx - ax) / length, (by - ay) / length


def dressing():
    """The props: palms along the coasts and shrubs on the lobes (only what a building clears), street lamps and palms
    along the roads, the plateaus' parks (trees, hedges, benches) and parking lots (cars), the city's small things
    (dumpsters, bus stops, phone booths, billboards) by the buildings, rocks at the foot of the cliffs. Deterministic;
    computed for the quarter and mirrored where it matters for play (nothing here blocks a path)."""
    chooser = random.Random(1959)
    objects = []
    buildings = city_buildings()
    keep_clear = _prop_reserved_world()
    keep_clear += [(x, y, 170) for x, y in starts().values()]
    keep_clear += [(x, y, radius + 10) for _, x, y, _, radius in buildings]

    def free(x, y, spacing, allow_city=False):
        cx, cy = layout(x, y)
        if not (40 <= x <= SIZE - 40 and 40 <= y <= SIZE - 40):
            return False
        if not allow_city and (in_city(cx, cy, 1) or plateau_distance(cx, cy) < 2):
            return False
        if island_sdf(x, y) > -35 or _in_ramp_zone(cx, cy, 0.3):
            return False
        if any(math.hypot(x - kx, y - ky) < radius for kx, ky, radius in keep_clear):
            return False
        if road_clearance((cx, cy)) < 0.25:
            return False
        return all(math.hypot(x - ox, y - oy) >= spacing for _, ox, oy, _ in objects)

    def clump(templates, center, count, spread, spacing=18, allow_city=False):
        for _ in range(count * 6):
            if count == 0:
                break
            angle, distance = chooser.uniform(0, 2 * math.pi), spread * math.sqrt(chooser.random())
            x, y = center[0] + distance * math.cos(angle), center[1] + distance * math.sin(angle)
            if free(x, y, spacing, allow_city):
                objects.append((chooser.choice(templates), x, y, chooser.uniform(0, 2 * math.pi)))
                count -= 1

    # Palms just inside every coast.
    for x0, y0, x1, y1 in ALL_LAND:
        edges = [((x0, y0), (x1, y0), (0, 1)), ((x1, y0), (x1, y1), (-1, 0)), ((x1, y1), (x0, y1), (0, -1)),
                 ((x0, y1), (x0, y0), (1, 0))]
        for (ax, ay), (bx, by), (nx, ny) in edges:
            length = math.hypot(bx - ax, by - ay)
            for index in range(int(length / 2.2)):
                t = (index + 0.5) * 2.2 / length
                px, py = ax + (bx - ax) * t + nx * 1.3, ay + (by - ay) * t + ny * 1.3
                outside = (ax + (bx - ax) * t - nx * 0.4, ay + (by - ay) * t - ny * 0.4)
                if not is_land(*outside) and chooser.random() < 0.6:
                    clump(PALMS, world((px, py)), chooser.randint(1, 2), 30, 28)
    # Shrub clumps on each lobe.
    for number in sorted(BASES):
        kind, sx, sy = BASES[number]
        x0, y0, x1, y1 = mirror_rect(kind["outer"], sx, sy)
        for _ in range(14):
            point = (chooser.uniform(x0, x1), chooser.uniform(y0, y1))
            if is_land(*point):
                clump(SHRUBS, world(point), chooser.randint(2, 4), 40)
    # Trees and bushes on the low city's open ground (between the buildings, never on a road).
    for rect in mirrored_rects(CITY_RECTS):
        x0, y0, x1, y1 = rect
        for _ in range(int((x1 - x0) * (y1 - y0) / 10)):
            point = (chooser.uniform(x0, x1), chooser.uniform(y0, y1))
            if plateau_distance(*point) > 1.5:
                clump(CITY_TREES, world(point), chooser.randint(1, 3), 35, 26, True)
    # The middle's square: palms in rows round its edge and street lamps between them, as EA's squares (Astana's).
    for x0, y0, x1, y1 in mirrored_rects([PLAZA]):
        ring = [(x0 + 0.7, y0 + 0.7), (x1 - 0.7, y0 + 0.7), (x1 - 0.7, y1 - 0.7), (x0 + 0.7, y1 - 0.7)]
        for index in range(4):
            (ax, ay), (bx, by) = ring[index], ring[(index + 1) % 4]
            steps = max(int(math.hypot(bx - ax, by - ay) / 1.6), 1)
            for step in range(steps):
                t = step / steps
                x, y = world((ax + (bx - ax) * t, ay + (by - ay) * t))
                if free(x, y, 14, allow_city=True):
                    objects.append((STREET_LAMP if step % 2 else chooser.choice(STREET_PALMS), x, y, 0.0))
    # The plateaus' parks: trees round the edge of the lot, a bench or two, a hedge.
    buildings_world = [(x, y) for _, x, y, _, _ in buildings]
    buildings_world += [(x, y) for _, x, y, _ in pads_and_hospitals()]
    for cx, cy in _city()[1]:
        x, y = world((cx, cy))
        for corner in range(4):
            angle = math.radians(45 + 90 * corner) + world_angle(0)
            objects.append((chooser.choice(CITY_TREES), x + 24 * math.cos(angle), y + 24 * math.sin(angle),
                            chooser.uniform(0, 6.3)))
        objects.append(("ParkBench", x, y + 8, world_angle(90)))
        objects.append(("Hedge1", x - 12, y - 12, world_angle(0)))
    # Parking lots: a few cars in a row.
    for cx, cy in _city()[2]:
        for slot in range(-1, 2):
            if chooser.random() < 0.75:
                x, y = world((cx + slot * 0.6, cy))
                objects.append((chooser.choice(CARS), x, y, world_angle(90 if chooser.random() < 0.5 else 270)))
    # Small things by the buildings (one in three): a dumpster behind, a phone booth or bus stop by the street.
    for template, x, y, angle, radius in buildings:
        roll = chooser.random()
        if roll < 0.33:
            back = (x - math.cos(angle) * (radius + 14), y - math.sin(angle) * (radius + 14))
            if free(back[0], back[1], 14, True):
                objects.append(("TrashDumpster", back[0], back[1], angle))
        elif roll < 0.5:
            side = (x + math.cos(angle) * (radius + 16) + math.sin(angle) * radius,
                    y + math.sin(angle) * (radius + 16) - math.cos(angle) * radius)
            if free(side[0], side[1], 14, True):
                objects.append((chooser.choice(STREET_THINGS), side[0], side[1], angle))
    # Rocks at the foot of every plateau's cliff (not at the ramps): the quarter's, mirrored (they block a path).
    rocks = []
    for x0, y0, x1, y1 in ALL_PLATEAUS:
        for edge in range(4):
            for step in range(int(max(x1 - x0, y1 - y0) / 1.6)):
                t = chooser.random()
                if edge == 0:
                    point = (x0 + (x1 - x0) * t, y0 - 1.4)
                elif edge == 1:
                    point = (x0 + (x1 - x0) * t, y1 + 1.4)
                elif edge == 2:
                    point = (x0 - 1.4, y0 + (y1 - y0) * t)
                else:
                    point = (x1 + 1.4, y0 + (y1 - y0) * t)
                if point[0] > AXIS_X - 0.5 or point[1] > AXIS_Y - 0.5 or chooser.random() < 0.55:
                    continue
                if plateau_distance(*point) < 1.2 or land_sdf(*point) > -1:
                    continue
                x, y = world(point)
                if free(x, y, 30, True) and road_clearance(point) > 0.6:
                    rocks.append((chooser.choice(ROCKS), point))
    for template, point in rocks:
        for mirrored in mirrored_points([point]):
            x, y = world(mirrored)
            objects.append((template, x, y, chooser.uniform(0, 6.3)))
    # Street lamps and palms along the main roads (outside the base areas), on the sidewalks.
    lamps = []
    taken = buildings_world + [(x, y) for x, y, _ in _reserved_world()]
    for kind, line in all_roads():
        for index, (px, py, ux, uy) in enumerate(_polyline_points(line, 3.0)):
            for side in (-1, 1):
                offset = road_half_width(kind) + 0.5
                lx, ly = px - uy * side * offset, py + ux * side * offset
                x, y = world((lx, ly))
                if land_sdf(lx, ly) > -0.8 or plateau_distance(lx, ly) < 1.0 or _in_inner_perimeter(x, y):
                    continue
                if _in_ramp_zone(lx, ly) or road_clearance((lx, ly)) < -0.05:
                    continue
                if any(math.hypot(x - tx, y - ty) < 50 for tx, ty in taken) or \
                        any(math.hypot(x - ox, y - oy) < 45 for _, ox, oy, _ in lamps):
                    continue
                template = STREET_LAMP if index % 2 == 0 else chooser.choice(STREET_PALMS)
                lamps.append((template, x, y, math.atan2(*world_direction((ux, uy))[::-1])))
    return objects, lamps


# --- The map. ---

def trigger_text():
    with open(os.path.join(HERE, "bay_of_pigs.etg"), encoding="utf-8") as source:
        text = source.read()
    return "\n".join(line for line in text.split("\n") if not line.startswith("//"))


def untextured_models(agent, work):
    """The placed objects' models whose largest part has no texture, as the editor reads them (a missing or unloaded
    texture shows such a model grey, as EuroHighrise2's did in the editor before 15/12/2026)."""
    agent.get("/wait?until=models&timeout=600000")
    database = sqlite3.connect("file:%s?mode=ro" % os.path.join(work, "store.sqlite"), uri=True)
    result = []
    for (name,) in database.execute("select name from map_models where state = 'ready'"):
        parts = database.execute("select p.texture, length(p.indices) from map_model_parts p join map_models m "
                                 "on m.id = p.model_id where m.name = ?", (name,)).fetchall()
        if parts and not max(parts, key=lambda part: part[1])[0]:
            result.append(name)
    database.close()
    return sorted(result)


def build(agent, user_maps, work, test_scripts=None):
    agent.command("maps.user", user_maps)
    # 1. The map: land at 30, six start positions.
    agent.command("map.new", NAME, str(SIZE // 10), str(SIZE // 10), str(BORDER_CELLS), "%g" % LAND, GRASS, "6",
                  "replace")
    for number, (x, y) in starts().items():
        agent.command("map.start", str(number), "%d,%d" % (round(x), round(y)))

    # 2. Every height sample (the island, its coasts, the plateaus and their ramps).
    x0, y0, columns, rows, values = height_grid()
    # In bands of 61 rows, each sharing its first row with the last band's last (the agent server takes a body of about
    # 1 MB at most, a grid at least 2 x 2).
    for first in range(0, rows - 1, 60):
        count = min(61, rows - first)
        band = values[first * columns:(first + count) * columns]
        agent.command("terrain.heights", "%d,%d" % (x0, y0 + first * 10), "10", str(columns), str(count),
                      ",".join("%g" % value for value in band))

    # 3. Water: the whole map at 22 (the land stands above it).
    edge = BORDER_CELLS * 10 + 50
    sea = [(-edge, -edge), (SIZE + edge, -edge), (SIZE + edge, SIZE + edge), (-edge, SIZE + edge)]
    agent.command("water.area", "Bay", "%g" % WATER, "polygon:" + hormuz.points(sea))

    # 4. Textures: the sea bed deep and shallow, the coasts, the land; the city's patchwork (EA's way: grass, dirt and
    # concrete in patches, paved under the buildings, a paved square in the middle); the plateaus' rock sides and paved
    # tops with their patches, parks and parking lots; the ramps; the derricks' pads. The roads are the game's road
    # objects (step 6), not painted.
    paint = lambda shape, texture: agent.command("terrain.paint", "polygon:" + hormuz.points(shape), texture)  # noqa
    paint(sea, DEEP)
    for rect in ALL_LAND:
        paint(rect_polygon(rect, 70 / CELL), SHALLOW)
    for rect in ALL_LAND:
        paint(rect_polygon(rect, 24 / CELL), CLIFF_TEXTURE)
    for rect in ALL_LAND:
        paint(rect_polygon(rect, -8 / CELL), GRASS)
    chooser = random.Random(1962)
    for number in sorted(BASES):
        kind, sx, sy = BASES[number]
        bx0, by0, bx1, by1 = mirror_rect(kind["outer"], sx, sy)
        for _ in range(6):
            point = (chooser.uniform(bx0 + 10, bx1 - 10), chooser.uniform(by0 + 10, by1 - 10))
            if land_sdf(*point) < -3:
                paint(hormuz.blob(chooser, world(point), chooser.uniform(80, 150)), chooser.choice(GRASS_PATCHES))
    for rect in mirrored_rects(CITY_RECTS):
        paint(rect_polygon(rect, -8 / CELL), CITY_BASE)
    for rect in mirrored_rects(CITY_RECTS):
        x0r, y0r, x1r, y1r = rect
        for _ in range(int((x1r - x0r) * (y1r - y0r) / 10) + 1):
            point = (chooser.uniform(x0r, x1r), chooser.uniform(y0r, y1r))
            if land_sdf(*point) < -1.5:
                paint(hormuz.blob(chooser, world(point), chooser.uniform(45, 110)), chooser.choice(CITY_PATCHES))
    for rect in mirrored_rects([PLAZA]):
        paint(rect_polygon(rect, -8 / CELL), PLAZA_GROUND)
    for rect in ALL_PLATEAUS:
        paint(rect_polygon(rect, 1.6), PLATEAU_CLIFF_TEXTURE)
    for rect in ALL_PLATEAUS:
        paint(rect_polygon(rect, -0.1), PLATEAU_TOP)
    for rect in plateau_main_rects():
        x0r, y0r, x1r, y1r = rect
        for _ in range(int((x1r - x0r) * (y1r - y0r) / 14) + 1):
            point = (chooser.uniform(x0r + 1, x1r - 1), chooser.uniform(y0r + 1, y1r - 1))
            paint(hormuz.blob(chooser, world(point), chooser.uniform(35, 80)), chooser.choice(PLATEAU_PATCHES))
    buildings_city, parks, parkings = _city()
    for cx, cy in parks:
        paint(rect_polygon((cx - 0.95, cy - 0.95, cx + 0.95, cy + 0.95)), PARK_GROUND)
    for cx, cy in parkings:
        paint(rect_polygon((cx - 1.0, cy - 0.8, cx + 1.0, cy + 0.8)), PLATEAU_PATCHES[2])
    for template, x, y, angle, radius in buildings_city:
        half = radius * 0.85 + 10
        corners = [(-half, -half), (half, -half), (half, half), (-half, half)]
        paint([(x + u * math.cos(angle) - v * math.sin(angle), y + u * math.sin(angle) + v * math.cos(angle))
               for u, v in corners], LOT_GROUND)
    for x0r, y0r, x1r, y1r in _ramp_zones():
        paint(rect_polygon((x0r, y0r, x1r, y1r), -0.3), CITY_PATCHES[3])
    for x, y in derricks():
        agent.command("terrain.paint", "disc:%d,%d,55" % (x, y), DERRICK_PAD)
    # The stretched cliff texture on the slopes: a click on each base lobe's outer coast and on each side of each
    # plateau.
    for number in sorted(BASES):
        x, y = base_point(number, BASES[number][0]["coast"])
        agent.command("terrain.cliff_texture", "%d,%d" % (x, y))
    for x0r, y0r, x1r, y1r in plateau_main_rects():
        for point in (((x0r + x1r) / 2, y1r + 0.45), ((x0r + x1r) / 2, y0r - 0.45), (x0r - 0.45, (y0r + y1r) / 2),
                      (x1r + 0.45, (y0r + y1r) / 2)):
            if plateau_distance(*point) > 0.2 and not _in_ramp_zone(*point):
                x, y = world(point)
                agent.command("terrain.cliff_texture", "%d,%d" % (x, y))

    # 5. The map's own objects (the shipyard and its ships) and strings.
    agent.command("map.ini.set", hormuz.map_ini_text(test_scripts))
    # (No oil price string: the fixed oil price is not shown on screen.)
    for label, text in hormuz.strings(os.path.join(SHIPYARD, "map.str")):
        agent.command("map.str.set", label, text)
    # (17/12/2026) The author and description the map dialog shows under the preview (end_map::MapStringLabels), now
    # that the map ships in EndMaps.big (END 0.1.6).
    for label, text in hormuz.strings(os.path.join(HERE, "about.str")):
        agent.command("map.str.set", label, text)

    # 6. Objects, all the neutral player's.
    team = hormuz.neutral_team(agent)

    def place(template, x, y, angle, name=None):
        placed = agent.command("map.place", template, "%d" % round(x), "%d" % round(y), "%.4f" % angle, team)
        if name:
            agent.command("selection.set", str(placed["object"]))
            agent.command("selection.property", "objectName", "string", name)
        return placed

    for name, x, y, angle in shipyards():
        place("EndTechShipyard", x, y, angle, name)
    for x, y in derricks():
        place("TechOilDerrick", x, y, world_angle(0))
    for (x, y), (sx_, sy_) in zip(supply_docks(), starts().values()):
        place("SupplyDock", x, y, math.atan2(sy_ - y, sx_ - x))
    counts = {}
    for template, x, y, angle in pads_and_hospitals():
        counts[template] = counts.get(template, 0) + 1
        name = ("ReinforcementPad%d" if template == PAD else "Hospital%d") % counts[template]
        if template in BIBS:
            place(BIBS[template], x, y, angle)
        place(template, x, y, angle, name)
    for index, (x, y) in enumerate(bunkers()):
        cx, cy = layout(x, y)
        place("CivilianBunker01", x, y, world_angle(270 if cy < AXIS_Y else 90), "Bunker%d" % (index + 1))
    for template, mx, my in MONUMENTS:
        for point in mirrored_points([(mx, my)]):
            x, y = world(point)
            place(template, x, y, world_angle(270 if point[1] > AXIS_Y else 90))
    templates, point = CENTREPIECE
    x, y = world(point)
    for index, template in enumerate(templates):
        place(template, x, y, world_angle(90), "Centrepiece" if index == 0 else "Centrepiece%d" % (index + 1))
    for point in mirrored_points(WATER_TOWERS):
        x, y = world(point)
        place("WaterTower", x, y, world_angle(0))
    for template, x, y, angle, radius in city_buildings():
        if template in BIBS:
            place(BIBS[template], x, y, angle)
        place(template, x, y, angle)
    nature, lamps = dressing()
    for template, x, y, angle in nature + lamps:
        place(template, x, y, angle)
    agent.command("selection.set", "")
    # The roads and the sidewalks: WorldBuilder's road tool, two right clicks a segment; segments that share an end are
    # joined by the game (corners, T and X junctions).
    network = road_network_cached()
    for kind in sorted({kind for kind, _, _ in network}):
        agent.command("placement.road", kind)
        for _, a, b in [segment for segment in network if segment[0] == kind]:
            for point in (a, b):
                x, y = world(point)
                agent.command("map.click_right", "%d" % round(x), "%d" % round(y), "")
    agent.command("placement.road", SIDEWALK)
    for a, b in sidewalks():
        for point in (a, b):
            x, y = world(point)
            agent.command("map.click_right", "%d" % round(x), "%d" % round(y), "")
    agent.command("placement.object")
    # Waypoints (for scripts and tests): "Sea <n>" on the water off each base, "Sea <n>-<m>" off the mouth of the bay
    # between two neighbouring bases, "City Square" in the middle.
    agent.command("placement.waypoint")
    for number in sorted(BASES):
        x, y = sea_points(number)[1]
        agent.command("map.click_right", "%d" % x, "%d" % y, "")
        agent.command("selection.property", "waypointName", "string", "Sea %d" % number)
        agent.command("selection.set", "")
    for number in sorted(BASES):
        x, y = bay_mouth(number)
        agent.command("map.click_right", "%d" % x, "%d" % y, "")
        agent.command("selection.property", "waypointName", "string", "Sea %d-%d" % (number, ring_next(number)))
        agent.command("selection.set", "")
    x, y = city_square()
    agent.command("map.click_right", "%d" % x, "%d" % y, "")
    agent.command("selection.property", "waypointName", "string", "City Square")
    agent.command("selection.set", "")
    # A test copy's own waypoints, from <test scripts>.waypoints.json next to its scripts ({"name": [x, y], ...}).
    test_waypoints = os.path.splitext(test_scripts)[0] + ".waypoints.json" if test_scripts else None
    if test_waypoints and os.path.exists(test_waypoints):
        with open(test_waypoints, encoding="utf-8") as source:
            for name, (x, y) in sorted(json.load(source).items()):
                agent.command("map.click_right", "%d" % round(x), "%d" % round(y), "")
                agent.command("selection.property", "waypointName", "string", name)
                agent.command("selection.set", "")
    agent.command("placement.cancel")
    agent.command("placement.object")

    # 7. Areas: the skirmish AI's base areas, the city, the plateaus.
    for number in sorted(BASES):
        inner, outer = perimeters(number)
        agent.command("polygon.create", "InnerPerimeter%d" % number, hormuz.points(inner))
        agent.command("polygon.create", "OuterPerimeter%d" % number, hormuz.points(outer))
    agent.command("polygon.create", "City", hormuz.points(rect_polygon((116.0, 85.0, 157.0, 201.0))))
    for index, rect in enumerate(plateau_main_rects()):
        agent.command("polygon.create", "Plateau %d" % (index + 1), hormuz.points(rect_polygon(rect)))

    # 8. The trigger set: the fixed oil price (not shown on screen: it never changes).
    agent.command("triggers.set_all_text", trigger_text())
    errors = agent.get("/map/triggers")["errors"]
    if errors:
        raise SystemExit("trigger errors: %s" % errors)

    # 9. The computer players' ships (as on Hormuz), and a test copy's scripts.
    spec = os.path.join(work, "ai-additions.json")
    scb = os.path.join(work, "ai-additions.scb")
    subprocess.run([sys.executable, "-I", os.path.join(SHIPYARD, "ai_additions.py"), spec], check=True)
    subprocess.run([sys.executable, "-I", ADD_MAP_SCRIPTS, "--scb", spec, scb], check=True)
    agent.command("scripts.import", scb)
    if test_scripts:
        hormuz.import_test_scripts(agent, work, test_scripts)

    # 10. Checks on what the editor holds, then save.
    print("map %d x %d; objects: %d civilian buildings, %d props, %d road segments, %d sidewalks" % (
        SIZE, SIZE, len(city_buildings()), len(nature) + len(lamps), len(road_network_cached()), len(sidewalks())))
    return save_checked(agent, user_maps, work, team)


def save_checked(agent, user_maps, work, team):
    """Checks on what the editor holds (the shipyards and derricks, all the neutral player's; every model textured),
    then saves the map as <user_maps>/<NAME>/<NAME>.endmap."""
    placed_shipyards = agent.get("/map/objects?template=EndTechShipyard")["objects"]
    placed_derricks = agent.get("/map/objects?template=TechOilDerrick")["objects"]
    if len(placed_shipyards) != len(shipyards()) or len(placed_derricks) != len(derricks()):
        raise SystemExit("on the map: %d shipyards, %d derricks" % (len(placed_shipyards), len(placed_derricks)))
    owners = {row["owner"] for row in placed_shipyards + placed_derricks}
    if owners != {team}:
        raise SystemExit("owners: %s" % sorted(owners))
    untextured = untextured_models(agent, work)
    if untextured:
        raise SystemExit("models drawn without a texture (their largest part has none): %s" % untextured)
    path = os.path.join(user_maps, NAME, NAME + ".endmap")
    agent.command("map.save", path)
    return path


def test_copy(agent, base_path, user_maps, work, test_scripts):
    """The test copy `build` makes with `test_scripts`, from the map `build` saved without them: the same file, byte
    for byte (compared for every test copy of run-bay-of-pigs-map-tests-macos.sh on 19/12/2026), as
    ../hormuz/build_hormuz_map.py's test_copy. A copy with its own waypoints (<test scripts>.waypoints.json: `build`
    places them among the map's) is built whole instead."""
    if os.path.exists(os.path.splitext(test_scripts)[0] + ".waypoints.json"):
        return build(agent, user_maps, work, test_scripts)
    agent.command("map.open", base_path)
    if os.path.exists(os.path.splitext(test_scripts)[0] + ".ini"):
        agent.command("map.ini.set", hormuz.map_ini_text(test_scripts))
    hormuz.import_test_scripts(agent, work, test_scripts)
    return save_checked(agent, user_maps, work, hormuz.neutral_team(agent))


def main(argv):
    # --copy <user Maps folder> <test scripts.json>, any number of times (as build_hormuz_map.py's).
    argv, copies = hormuz.copy_arguments(argv)
    if len(argv) not in (5, 6) or (copies and len(argv) == 6):
        sys.stderr.write(__doc__)
        return 2
    cli, zh_data, generals_data, user_maps = argv[1], argv[2], argv[3], os.path.abspath(argv[4])
    os.makedirs(user_maps, exist_ok=True)
    work = tempfile.mkdtemp(prefix="bay-of-pigs-map-")
    port = hormuz.free_port()
    server = subprocess.Popen([cli, zh_data, "--base", generals_data, "--db", os.path.join(work, "store.sqlite"),
                               # An official map of EndMaps.big: saved under its own name (the apps refuse that name).
                               "--build-official-maps", "--serve", str(port)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        agent = hormuz.AgentServer("http://127.0.0.1:%d" % port)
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
