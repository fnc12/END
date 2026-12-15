#!/usr/bin/env python3
"""Build the skirmish map "Bay of Pigs" (6 players) from nothing, through the END Editor's agent server only.

    build_bay_of_pigs_map.py <end-editor-cli> <Zero Hour data> <Generals data> <user Maps folder> [<test scripts.json>]

The same workflow as ../hormuz/build_hormuz_map.py (its agent client and helpers are reused): `end-editor-cli --serve`
with a throwaway store, agent commands only, the map written as <user Maps folder>/Bay of Pigs/Bay of Pigs.endmap
("Bay of Pigs (6)" in the skirmish list). With <test scripts.json> a test copy is made (the scripts imported for the
civilian player). Nothing of the game is written into the repository. Exit code 0 when saved.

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
PADS = [(129.0, 143.0), (144.0, 143.0)]  # RA2's two airports
BUNKERS = [(131.5, 128.5), (141.5, 128.5), (131.5, 157.5), (141.5, 157.5)]
# Derricks off the lobes (the quarter): the side plateau's, the big plateau's two (mirrored: four).
PLATEAU_DERRICKS = [(115.5, 121.5), (131.5, 112.5), (131.5, 115.5)]
# The middle's monuments (RA2's flags and statues) and water towers, the quarter.
MONUMENTS = [("StatueRoman", 124.5, 123.5), ("StatueAngel", 130.5, 123.5), ("StatueLenin", 136.5, 123.5),
             ("StatueAngel", 136.5, 131.5), ("StatueRoman", 136.5, 137.5), ("Fountain1", 136.5, 143.0)]
WATER_TOWERS = [(132.5, 138.5)]
# Civilian buildings in RA2's places (garrisonable stand-ins) and more along the roads, the quarter: template, x, y,
# the direction its front faces (layout degrees: 0 +x, 90 +y).
CIVILIAN_BUILDINGS = [
    ("GreekShop", 99.5, 103.5, 90), ("GreekShop", 99.5, 111.5, 270),  # RA2's houses on the side lobe's neck
    ("Shack", 110.5, 132.5, 0), ("MogadishuHouse05", 115.5, 129.5, 0), ("FarmHouse", 122.5, 131.5, 90),
    ("CivilianHighrise02", 133.5, 92.5, 0), ("AsianOffice02", 136.5, 114.0, 270),  # RA2's tall city buildings
    ("StanSmallRetail01", 131.5, 78.5, 0), ("StanConvenienceStore02", 131.5, 82.5, 0),  # along the end lobe's road
    ("StanRestaurant01", 103.5, 105.0, 90), ("StanSmallRetail02", 110.5, 105.0, 90),  # along the side lobe's road
    ("ChinaRetail02", 103.5, 112.0, 270), ("StanSmallRetail03", 110.5, 112.0, 270),
    ("StanApartment02", 124.5, 101.5, 180), ("CivilianHighrise01", 124.5, 115.5, 180),  # by the west road
]
STREET_LAMPS = [(124.5, 86.5), (117.5, 87.5), (117.5, 94.5), (117.5, 101.5)]  # RA2's street lights
# Roads (the quarter, polylines): the end lobe's down to the big plateau, the west road round the plateau, the side
# lobe's, the strip, the boulevard through the middle (two lanes round the monuments).
ROADS = [
    [(136.5, 62.0), (136.5, 95.0)],
    [(136.5, 88.5), (121.5, 88.5), (121.5, 126.0), (136.5, 126.0)],
    [(84.0, 108.5), (124.5, 108.5)],
    [(134.5, 126.0), (134.5, 143.0)],
]
ROAD_WIDTH = 40
# The plateau tops' city blocks: lots PLATEAU_PITCH apart (cells), a lot PLATEAU_LOT wide, streets between.
PLATEAU_PITCH = 3.2
PLATEAU_LOT = 2.0
PLATEAU_BUILDINGS = [  # garrisonable, (template, the larger of its geometry radii): a lot's size or less
    ("CivilianHighrise01", 29), ("CivilianHighrise02", 31), ("EuroHighrise2", 21), ("AsianApartment01", 21),
    ("AsianHotel01", 24), ("StanApartment02", 26), ("ChinaRetail02", 25), ("MogadishuHouse05", 28),
    ("StanSmallRetail02", 24), ("StanRestaurant01", 25),
]

# Textures (as Hormuz's and version 1's).
DEEP = "SandMediumType9blue2"
SHALLOW = "SandType3wet"
CLIFF_TEXTURE = "CliffLargeType9"
GRASS = "GrassLargeType2"
GRASS_PATCHES = ["GrassMediumType29", "SandMediumType13grassy", "GrassMediumType27olive", "DirtMediumType12"]
CITY_GROUND = "ConcreteType1"
ROAD = "AsphaltType1"
PLATEAU_TOP = "ConcreteType3"
PLATEAU_STREET = "AsphaltType1"
DERRICK_PAD = "DirtMediumType8"
CITY_RECTS = [(116, 85, 136, 103), (117, 104, 136, 133), (104, 134, 136, 135), (120, 136, 136, 142)]  # no trees
PLAZA = (125, 136, 136, 142)  # the middle neck's paved square (the quarter), the low city otherwise grass as RA2's

PALMS = ["TreePalm1", "TreePalm2", "TreePalm1short", "TreePalm2short", "TreePalm03", "TreePalm04"]
SHRUBS = ["Bush01", "Bush02", "Bush03", "Bush04", "Bush05", "Bush06", "Bush07", "TreeDogwood1", "TreeDogwood4"]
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


# --- Heights. ---

def ground_height(x, y):
    cx, cy = layout(x, y)
    distance = land_sdf(cx, cy) * CELL
    if distance <= 0:
        height = LAND
    elif distance >= CLIFF:
        height = SEA_BED
    else:
        height = LAND - (LAND - SEA_BED) * distance / CLIFF
    if distance < CLIFF and 95 <= cx <= 178 and 90 <= cy <= 196:
        above = plateau_distance(cx, cy) * CELL
        if above < PLATEAU_CLIFF:
            height = max(height, PLATEAU_HEIGHT - (PLATEAU_HEIGHT - LAND) * above / PLATEAU_CLIFF)
        if distance <= 0:
            for axis, low, high, side0, side1 in ALL_RAMPS:
                along, side = (cx, cy) if axis == "x" else (cy, cx)
                if side0 <= side <= side1:
                    t = (along - low) / (high - low)
                    if 0 <= t <= 1:
                        height = LAND + (PLATEAU_HEIGHT - LAND) * t
    return round(height / HEIGHT_STEP) * HEIGHT_STEP


def height_grid():
    x0 = y0 = -BORDER_CELLS * 10
    count = SIZE // 10 + 2 * BORDER_CELLS + 1
    values = []
    for row in range(count):
        y = y0 + row * 10
        for column in range(count):
            values.append(ground_height(x0 + column * 10, y))
    return x0, y0, count, count, values


# --- The city. ---

def _ramp_landings():
    """Layout rectangles kept free at each ramp: its slope and 2.2 cells of the plateau's top beyond it."""
    result = []
    for axis, low, high, side0, side1 in ALL_RAMPS:
        beyond = high + (2.2 if high > low else -2.2)
        a, b = min(low, beyond), max(low, beyond)
        result.append((a, side0 - 0.5, b, side1 + 0.5) if axis == "x" else (side0 - 0.5, a, side1 + 0.5, b))
    return result


def civilian_buildings():
    """RA2's civilian buildings and those along the roads (template, x, y, angle)."""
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


def plateau_buildings():
    """The plateau tops' city blocks: a garrisonable building on every lot of a grid round each plateau's middle, off
    its edges, its ramps' landings, its derricks and the buildings in RA2's places. Deterministic."""
    chooser = random.Random(1961)
    reserved = [(layout(x, y), 1.5) for x, y in derricks()]
    reserved += [(layout(x, y), 1.4 + (0.6 if t == "AsianOffice02" else 0.2)) for t, x, y, _ in civilian_buildings()]
    landings = _ramp_landings()
    result = []
    lot = PLATEAU_LOT / 2
    for rect in plateau_main_rects():
        x0, y0, x1, y1 = rect
        middle = ((x0 + x1) / 2, (y0 + y1) / 2)
        rows = int((x1 - x0) / PLATEAU_PITCH) + 2
        for i in range(-rows, rows + 1):
            for j in range(-rows, rows + 1):
                cx, cy = middle[0] + i * PLATEAU_PITCH, middle[1] + j * PLATEAU_PITCH
                # On a top (this one, or its extension), 0.6 cells or more inside the edge.
                if not any(r[0] + 0.6 + lot <= cx <= r[2] - 0.6 - lot and r[1] + 0.6 + lot <= cy <= r[3] - 0.6 - lot
                           for r in ALL_PLATEAUS if rect_distance(r, *middle) < 12):
                    continue
                if not (x0 - 7 <= cx <= x1 + 7 and y0 - 7 <= cy <= y1 + 7):
                    continue
                if any(a - lot <= cx <= c + lot and b - lot <= cy <= d + lot for a, b, c, d in landings):
                    continue
                if any(math.hypot(cx - px, cy - py) < radius + lot for (px, py), radius in reserved):
                    continue
                if any(abs(cx - layout(*p[1:3])[0]) < 0.3 and abs(cy - layout(*p[1:3])[1]) < 0.3 for p in result):
                    continue
                template, _ = chooser.choice(PLATEAU_BUILDINGS)
                x, y = world((cx, cy))
                result.append((template, x, y, world_angle(chooser.choice((0, 90, 180, 270)))))
    return result


def plateau_objects():
    """Everything placed on a plateau's top (template, x, y): buildings and derricks."""
    objects = [(t, x, y) for t, x, y, _ in plateau_buildings() + civilian_buildings() if on_plateau(x, y, 0.5)]
    objects += [("TechOilDerrick", x, y) for x, y in derricks() if on_plateau(x, y, 0.5)]
    return objects


def _polyline_points(line, step):
    for (ax, ay), (bx, by) in zip(line, line[1:]):
        length = math.hypot(bx - ax, by - ay)
        count = max(1, int(length / step))
        for index in range(count + 1):
            t = index / count
            yield ax + (bx - ax) * t, ay + (by - ay) * t, (bx - ax) / length, (by - ay) / length


def all_roads():
    lines = []
    for line in ROADS:
        for sx in (1, -1):
            for sy in (1, -1):
                mirrored = [mirror_point(p, sx, sy) for p in line]
                if mirrored not in lines:
                    lines.append(mirrored)
    return lines


def _in_inner_perimeter(x, y):
    for number in BASES:
        kind, sx, sy = BASES[number]
        points = [mirror_point(p, sx, sy) for p in kind["inner"]]
        xs, ys = [p[0] for p in points], [p[1] for p in points]
        cx, cy = layout(x, y)
        if min(xs) - 1 <= cx <= max(xs) + 1 and min(ys) - 1 <= cy <= max(ys) + 1:
            return True
    return False


def dressing():
    """Palms along the lobes' coasts, shrub clumps on the lobes (only what a building clears: SHRUBBERY), street lamps
    along the roads (outside the base areas), RA2's street lights. Deterministic."""
    chooser = random.Random(1959)
    objects = []
    keep_clear = [(x, y, 170) for x, y in starts().values()]
    keep_clear += [(x, y, 250) for _, x, y, _ in shipyards()]
    keep_clear += [(x, y, 90) for x, y in derricks() + supply_docks()]
    road_points = [(world((px, py))) for line in all_roads() for px, py, _, _ in _polyline_points(line, 0.5)]

    def city(x, y):
        cx, cy = layout(x, y)
        return any(x0 - 1 <= cx <= x1 + 1 and y0 - 1 <= cy <= y1 + 1 for x0, y0, x1, y1 in mirrored_rects(CITY_RECTS)) \
            or plateau_distance(cx, cy) < 2

    def free(x, y, spacing):
        if not (40 <= x <= SIZE - 40 and 40 <= y <= SIZE - 40) or city(x, y):
            return False
        if island_sdf(x, y) > -35:
            return False
        if any(math.hypot(x - cx, y - cy) < radius for cx, cy, radius in keep_clear):
            return False
        if any(abs(x - rx) < 45 and abs(y - ry) < 45 for rx, ry in road_points):
            return False
        return all(math.hypot(x - ox, y - oy) >= spacing for _, ox, oy, _ in objects)

    def clump(templates, center, count, spread, spacing=18):
        for _ in range(count * 6):
            if count == 0:
                break
            angle, distance = chooser.uniform(0, 2 * math.pi), spread * math.sqrt(chooser.random())
            x, y = center[0] + distance * math.cos(angle), center[1] + distance * math.sin(angle)
            if free(x, y, spacing):
                objects.append((chooser.choice(templates), x, y, chooser.uniform(0, 2 * math.pi)))
                count -= 1

    # Palms just inside every coast (along each land rectangle's edges where it is the coast).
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
    # Street lamps: RA2's, then both sides of every road every 5 cells (not in a base area, not on a building).
    lamps = []
    taken = [(x, y) for _, x, y, _ in civilian_buildings() + plateau_buildings()]
    taken += [world(p) for p in mirrored_points([(m[1], m[2]) for m in MONUMENTS] + WATER_TOWERS + PADS[:1])]
    taken += [world(p) for p in BUNKERS] + [(x, y) for _, x, y, _ in shipyards()]
    for point in mirrored_points(STREET_LAMPS):
        x, y = world(point)
        lamps.append((STREET_LAMP, x, y, 0.0))
    for line in all_roads():
        for index, (px, py, ux, uy) in enumerate(_polyline_points(line, 5.0)):
            for side in (-1, 1):
                lx, ly = px - uy * side * 1.15, py + ux * side * 1.15
                x, y = world((lx, ly))
                if land_sdf(lx, ly) > -0.8 or plateau_distance(lx, ly) < 0.8 or _in_inner_perimeter(x, y):
                    continue
                if any(math.hypot(x - tx, y - ty) < 75 for tx, ty in taken) or \
                        any(math.hypot(x - ox, y - oy) < 60 for _, ox, oy, _ in lamps):
                    continue
                lamps.append((STREET_LAMP, x, y, math.atan2(*world_direction((ux, uy))[::-1])))
    return objects, lamps


# --- The map. ---

def trigger_text():
    with open(os.path.join(HERE, "bay_of_pigs.etg"), encoding="utf-8") as source:
        text = source.read()
    return "\n".join(line for line in text.split("\n") if not line.startswith("//"))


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

    # 4. Textures: the sea bed deep and shallow, the coasts, the land, the city, the plateaus, the roads.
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
    for rect in mirrored_rects([PLAZA]):
        paint(rect_polygon(rect, -8 / CELL), CITY_GROUND)
    for rect in ALL_PLATEAUS:
        paint(rect_polygon(rect, 0.5), CLIFF_TEXTURE)
    for rect in ALL_PLATEAUS:
        paint(rect_polygon(rect, -0.1), PLATEAU_TOP)
    for rect in plateau_main_rects():  # the plateau tops' streets, between the lots
        x0r, y0r, x1r, y1r = rect
        middle = ((x0r + x1r) / 2, (y0r + y1r) / 2)
        for k in range(-4, 4):
            sx_line = middle[0] + (k + 0.5) * PLATEAU_PITCH
            sy_line = middle[1] + (k + 0.5) * PLATEAU_PITCH
            if x0r + 0.5 < sx_line < x1r - 0.5:
                agent.command("terrain.paint", "path:28;%s" % hormuz.points(
                    [world((sx_line, y0r + 0.3)), world((sx_line, y1r - 0.3))]), PLATEAU_STREET)
            if y0r + 0.5 < sy_line < y1r - 0.5:
                agent.command("terrain.paint", "path:28;%s" % hormuz.points(
                    [world((x0r + 0.3, sy_line)), world((x1r - 0.3, sy_line))]), PLATEAU_STREET)
    for axis, low, high, side0, side1 in ALL_RAMPS:
        a, b = min(low, high), max(low, high)
        rect = (a, side0, b, side1) if axis == "x" else (side0, a, side1, b)
        paint(rect_polygon(rect), ROAD)
    for line in all_roads():
        agent.command("terrain.paint", "path:%d;%s" % (ROAD_WIDTH, hormuz.points([world(p) for p in line])), ROAD)
    for x, y in derricks():
        agent.command("terrain.paint", "disc:%d,%d,55" % (x, y), DERRICK_PAD)
    # The stretched cliff texture on the slopes: a click on each base lobe's outer coast and each plateau's side.
    for number in sorted(BASES):
        x, y = base_point(number, BASES[number][0]["coast"])
        agent.command("terrain.cliff_texture", "%d,%d" % (x, y))
    for x0r, y0r, x1r, y1r in plateau_main_rects():
        x, y = world(((x0r + x1r) / 2, y1r + 0.2))
        agent.command("terrain.cliff_texture", "%d,%d" % (x, y))

    # 5. The map's own objects (the shipyard and its ships) and strings.
    with open(os.path.join(SHIPYARD, "map.ini"), encoding="utf-8") as source:
        map_ini = source.read()
    test_ini = os.path.splitext(test_scripts)[0] + ".ini" if test_scripts else None
    if test_ini and os.path.exists(test_ini):
        with open(test_ini, encoding="utf-8") as source:
            map_ini += "\n" + source.read()
    agent.command("map.ini.set", map_ini)
    # (The map has no strings of its own: the fixed oil price is not shown on screen.)
    for label, text in hormuz.strings(os.path.join(SHIPYARD, "map.str")):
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
    for index, point in enumerate(PADS):
        x, y = world(point)
        place("TechReinforcementPad", x, y, world_angle(90), "ReinforcementPad%d" % (index + 1))
    for index, point in enumerate(BUNKERS):
        x, y = world(point)
        place("CivilianBunker01", x, y, world_angle(270 if point[1] < AXIS_Y else 90), "Bunker%d" % (index + 1))
    for template, mx, my in MONUMENTS:
        for point in mirrored_points([(mx, my)]):
            x, y = world(point)
            place(template, x, y, world_angle(270 if point[1] > AXIS_Y else 90))
    for point in mirrored_points(WATER_TOWERS):
        x, y = world(point)
        place("WaterTower", x, y, world_angle(0))
    for template, x, y, angle in civilian_buildings() + plateau_buildings():
        place(template, x, y, angle)
    nature, lamps = dressing()
    for template, x, y, angle in nature + lamps:
        place(template, x, y, angle)
    agent.command("selection.set", "")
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
        with open(test_scripts, encoding="utf-8") as source:
            test_spec = {"sideGroups": [{"side": "PlyrCivilian", "group": "Test", "scripts": json.load(source)}]}
        test_spec_path = os.path.join(work, "test-scripts.json")
        with open(test_spec_path, "w", encoding="utf-8") as out:
            json.dump(test_spec, out)
        test_scb = os.path.join(work, "test-scripts.scb")
        subprocess.run([sys.executable, "-I", ADD_MAP_SCRIPTS, "--scb", test_spec_path, test_scb], check=True)
        agent.command("scripts.import", test_scb)

    # 10. Checks on what the editor holds, then save.
    placed_shipyards = agent.get("/map/objects?template=EndTechShipyard")["objects"]
    placed_derricks = agent.get("/map/objects?template=TechOilDerrick")["objects"]
    if len(placed_shipyards) != len(shipyards()) or len(placed_derricks) != len(derricks()):
        raise SystemExit("on the map: %d shipyards, %d derricks" % (len(placed_shipyards), len(placed_derricks)))
    owners = {row["owner"] for row in placed_shipyards + placed_derricks}
    if owners != {team}:
        raise SystemExit("owners: %s" % sorted(owners))
    print("map %d x %d; objects: %d civilian buildings, %d plateau buildings, %d props" % (
        SIZE, SIZE, len(civilian_buildings()), len(plateau_buildings()), len(nature) + len(lamps)))
    path = os.path.join(user_maps, NAME, NAME + ".endmap")
    agent.command("map.save", path)
    return path


def main(argv):
    if len(argv) not in (5, 6):
        sys.stderr.write(__doc__)
        return 2
    cli, zh_data, generals_data, user_maps = argv[1], argv[2], argv[3], os.path.abspath(argv[4])
    os.makedirs(user_maps, exist_ok=True)
    work = tempfile.mkdtemp(prefix="bay-of-pigs-map-")
    port = hormuz.free_port()
    server = subprocess.Popen([cli, zh_data, "--base", generals_data, "--db", os.path.join(work, "store.sqlite"),
                               "--serve", str(port)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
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
    finally:
        server.terminate()
        server.wait()
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
