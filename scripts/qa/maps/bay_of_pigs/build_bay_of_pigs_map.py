#!/usr/bin/env python3
"""Build the skirmish map "Bay of Pigs" (6 players) from nothing, through the END Editor's agent server only.

    build_bay_of_pigs_map.py <end-editor-cli> <Zero Hour data> <Generals data> <user Maps folder> [<test scripts.json>]

The same workflow as ../hormuz/build_hormuz_map.py (its agent client and helpers are reused): `end-editor-cli --serve`
with a throwaway store, agent commands only, the map written as <user Maps folder>/Bay of Pigs/Bay of Pigs.endmap
("Bay of Pigs (6)" in the skirmish list). With <test scripts.json> a test copy is made (the scripts imported for the
civilian player). Nothing of the game is written into the repository. Exit code 0 when saved.

The owner's design (13/12/2026), after Red Alert 2 Yuri's Revenge's "Bay of Pigs" (its mechanics and feel, not its
picture): one island in a sea that goes all around it; six bases, each on its own lobe at the end of a causeway, with
a bay between every two neighbours, so a ship sails round the island and reaches every base from the sea; a contested
city in the middle with raised urban plateaus, garrisonable civilian buildings, two Tech Reinforcement Pads (Zero
Hour's nearest to RA2's tech airports: free reinforcements) and four neutral garrisonable bunkers (CivilianBunker01);
oil at a FIXED $200 a deposit (bay_of_pigs.etg; no tension, no price change), Tech Oil Derricks near each base and on
the plateaus; static capturable tech shipyards (../shipyard/map.ini: a Barracks needed, only the transport without a
War Factory); the computer players use ships (../shipyard/ai_additions.py, as on Hormuz).

The layout (Hormuz's scale: its base areas, its land and sea heights, its shipyard and beach geometry):
- 4800 x 4800 (Hormuz 3500 x 3500 for 4 players; here a sea 400 wide or more all round the island), border 30.
- The island: a city disk (radius 800) in the middle, six causeways (360 wide) out to six round base lobes (radius
  520, 1500 from the middle, start 1 south-west and then clockwise, every 60 degrees). The coasts are steep (22 down in
  20 units, as Hormuz's); the land is only 8 above the water, too little for the engine's cliff, so an amphibious
  transport comes ashore anywhere (as in RA2). Sand beaches (gentle ramps) mark the landing places: one on each base
  lobe, opposite its shipyard, three on the city's coast (one in front of each plateau).
- The city: three plateaus (56 high, 26 above the land: a battleship floats at 26 and cannot aim 10 above itself, so
  the plateaus are safe from the sea; the low city near the bays is not) at 0, 120 and 240 degrees, each with two
  derricks and three garrisonable buildings and a free middle (a tunnel's spot); low streets between them with blocks of
  garrisonable buildings, avenues kept clear from each causeway to the central square; the square with the two
  Reinforcement Pads and the four bunkers.
- Tech shipyards: nine. One on each base lobe's own straight coast (its own: inside the base area, like Hormuz's two per
  shore for two players), three in the city at the inner end of the bays at 60, 180 and 300 degrees (contested).
- Derricks: 18 (each base 2 near its causeway, each plateau 2). RA2's map had 26; Zero Hour's derrick pays $200 every
  12 s ($1000 a minute) and a $1000 capture bonus, so 18 is about $3000 a minute a player when shared evenly.
- A supply dock in each base (the base's start money source; no contested supply: RA2's map had no ore, oil is the
  economy).
Every number above and below is a PLACEHOLDER to be checked by the owner's playtest (balance is a guess).

Coordinates are world units from the playable area's south-west corner, +y north (as map.place and the radar).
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
SIZE = 4800
BORDER_CELLS = 30
LAND = 30.0
SEA_BED = 8.0
WATER = 22.0
CLIFF = 20  # the coast's slope from the land down to the sea bed
WATER_EDGE = 7  # the water meets the cliff this far out of the coast line (22 is 8/22 of the way down)
HEIGHT_STEP = 0.625  # the map's height unit
CENTER = (SIZE / 2, SIZE / 2)

# The island.
CITY_RADIUS = 800
CITY_CHORD = 770  # the city's straight coast at each city shipyard
BASE_DISTANCE = 1500  # from the middle to a base lobe's centre
LOBE_RADIUS = 520
LOBE_CHORD = 450  # the lobe's straight coast (its shipyard), from the lobe's centre
CAUSEWAY_HALF = 180
CAUSEWAY_FROM = 600  # the causeway's centre line starts inside the city disk
FILLET = 110  # the smooth join of a causeway with the city and its lobe
WOBBLE = 9  # the coasts' irregularity (none at shipyards and beaches)

# Start positions (map.new's ring order: 1 south-west, then clockwise) and their directions from the middle.
BASE_ANGLES = {1: 210, 2: 150, 3: 90, 4: 30, 5: 330, 6: 270}
SHIPYARD_TURN = 50  # a base's shipyard stands this many degrees anticlockwise of its outward direction
BEACH_TURN = -55  # its beach this many degrees clockwise
CITY_SHIPYARD_ANGLES = [60, 180, 300]
PLATEAU_ANGLES = [0, 120, 240]

# Plateaus (raised city blocks): local frame u across, v outward from the middle.
PLATEAU_DISTANCE = 460
PLATEAU_HALF = 115  # the flat top's half size
PLATEAU_SLOPE = 125  # 26 over 125: walkable
PLATEAU_HEIGHT = LAND + 26

# Beaches: a ramp from the sea bed BEACH_OUT out of the coast up to the land BEACH_IN in, BEACH_HALF to each side.
BEACH_HALF = 80
BEACH_OUT = 140
BASE_BEACH_IN = 120
CITY_BEACH_IN = 60  # in front of a plateau: the ramp meets the foot of its slope
HANGAR_FROM_WATER = 112  # as on Hormuz (END-SHIPYARD-DESIGN.md 10.1)

# The central square: the two Reinforcement Pads and the four bunkers around them.
SQUARE_RADIUS = 200
STREET_GAP = 34  # the least room between two city buildings (a tank passes)
PADS = [(-90, 0), (90, 0)]
BUNKERS = [(120, 120), (-120, 120), (-120, -120), (120, -120)]

# City buildings: garrisonable stock buildings (GarrisonContain), by size (the larger of their geometry radii).
LOW_CITY_BUILDINGS = [
    ("StanApartment01", 50), ("StanApartment02", 26), ("StanHotel01", 37), ("StanSmallRetail01", 20),
    ("StanSmallRetail02", 24), ("StanSmallRetail03", 20), ("StanConvenienceStore01", 15),
    ("StanConvenienceStore02", 20), ("StanRestaurant01", 25), ("StanRestaurant02", 20), ("GreekHouse1", 55),
    ("GreekHouse2", 50), ("GreekShop", 38), ("CivilianHighrise01", 29), ("CivilianHighrise02", 31),
    ("EuroHighrise2", 21), ("ChinaRetail01", 32), ("ChinaRetail02", 25), ("MogadishuHouse05", 28),
    ("AsianApartment01", 21), ("StanSovietOffice01", 79),
]
# Each plateau: template, local u, local v (v outward), the derricks at the side towards the middle.
PLATEAU_BUILDINGS = [("CivilianHighrise02", -66, 62), ("StanHotel01", 68, 62), ("StanSmallRetail01", 0, 92)]
PLATEAU_DERRICKS = [(-62, -60), (62, -60)]
# Each base: its two derricks (degrees from its inward direction, distance from the start) and its supply dock.
BASE_DERRICKS = [(-62, 330), (62, 330)]
SUPPLY_DOCK = (-5, 300)  # degrees from the outward direction, distance

# The skirmish AI's base areas.
INNER_RADIUS = 430
INNER_CHORD = 400
OUTER_RADIUS = 720

# Textures (Terrain.ini types).
DEEP = "SandMediumType9blue2"
SHALLOW = "SandType3wet"
CLIFF_TEXTURE = "CliffLargeType9"
BEACH_SAND = "SandMediumType13b"
GRASS = "GrassLargeType2"
GRASS_PATCHES = ["GrassMediumType29", "SandMediumType13grassy", "GrassMediumType27olive", "DirtMediumType12"]
CITY_GROUND = "ConcreteType1"
AVENUE = "AsphaltType1"
CAUSEWAY_ROAD = "DirtMediumType9"
SQUARE = "Cobble02"
PLATEAU_TOP = "ConcreteType3"
DERRICK_PAD = "DirtMediumType8"

PALMS = ["TreePalm1", "TreePalm2", "TreePalm1short", "TreePalm2short", "TreePalm03", "TreePalm04"]
SHRUBS = ["Bush01", "Bush02", "Bush03", "Bush04", "Bush05", "Bush06", "Bush07", "TreeDogwood1", "TreeDogwood4"]
STREET_LAMP = "StreetLamp"
CITY_CLUTTER = ["BusStop", "MailBox", "FireHydrantRed", "TrashCanA", "ParkBench", "PhoneBoothRed", "Dumpster"]


def unit(degrees):
    return math.cos(math.radians(degrees)), math.sin(math.radians(degrees))


def add(point, direction, distance):
    return point[0] + direction[0] * distance, point[1] + direction[1] * distance


def lobe_centre(number):
    return add(CENTER, unit(BASE_ANGLES[number]), BASE_DISTANCE)


def shipyard_direction(number):
    return unit(BASE_ANGLES[number] + SHIPYARD_TURN)


# Signed distances (negative on land).

def smooth_min(a, b, k=FILLET):
    h = max(k - abs(a - b), 0.0) / k
    return min(a, b) - h * h * k / 4


def disk_sdf(x, y):
    dx, dy = x - CENTER[0], y - CENTER[1]
    distance = math.hypot(dx, dy) - CITY_RADIUS
    for angle in CITY_SHIPYARD_ANGLES:
        ux, uy = unit(angle)
        distance = max(distance, dx * ux + dy * uy - CITY_CHORD)
    return distance


def lobe_sdf(number, x, y):
    cx, cy = lobe_centre(number)
    ux, uy = shipyard_direction(number)
    return max(math.hypot(x - cx, y - cy) - LOBE_RADIUS, (x - cx) * ux + (y - cy) * uy - LOBE_CHORD)


def causeway_sdf(number, x, y):
    ux, uy = unit(BASE_ANGLES[number])
    ax, ay = add(CENTER, (ux, uy), CAUSEWAY_FROM)
    length = BASE_DISTANCE - CAUSEWAY_FROM
    t = max(0.0, min(length, (x - ax) * ux + (y - ay) * uy))
    return math.hypot(x - (ax + ux * t), y - (ay + uy * t)) - CAUSEWAY_HALF


def wobble(x, y):
    """The coasts' irregularity, none near a shipyard or a beach (their coasts stay straight)."""
    weight = 1.0
    for (bx, by), _ in beaches() + [(spot[:2], None) for spot in shipyards_coast()]:
        weight = min(weight, max(0.0, (math.hypot(x - bx, y - by) - 260) / 160))
    if weight == 0:
        return 0.0
    return weight * WOBBLE * (math.sin(x / 97.0 + 0.3) * math.cos(y / 83.0) + 0.6 * math.sin((x + 2 * y) / 47.0))


def island_sdf(x, y, with_wobble=True):
    distance = disk_sdf(x, y)
    for number in BASE_ANGLES:
        distance = smooth_min(distance, causeway_sdf(number, x, y))
    for number in BASE_ANGLES:
        distance = smooth_min(distance, lobe_sdf(number, x, y))
    if with_wobble and abs(distance) < 60:
        distance += wobble(x, y)
    return distance


# Gameplay spots.

_BEACHES = None
_SHIPYARD_COASTS = None


def shipyards_coast():
    """(x, y, outward unit vector, name): the point of each shipyard's straight coast, the sea's direction."""
    global _SHIPYARD_COASTS
    if _SHIPYARD_COASTS is None:
        spots = []
        for number in sorted(BASE_ANGLES):
            direction = shipyard_direction(number)
            point = add(lobe_centre(number), direction, LOBE_CHORD)
            spots.append((point[0], point[1], direction, "ShipyardBase%d" % number))
        for index, angle in enumerate(CITY_SHIPYARD_ANGLES):
            direction = unit(angle)
            point = add(CENTER, direction, CITY_CHORD)
            spots.append((point[0], point[1], direction, "ShipyardCity%d" % (index + 1)))
        _SHIPYARD_COASTS = spots
    return _SHIPYARD_COASTS


def shipyards():
    """(name, x, y, angle): the hangar HANGAR_FROM_WATER from the water's edge; the sea on its -x side."""
    result = []
    for x, y, (ux, uy), name in shipyards_coast():
        hx, hy = add((x, y), (ux, uy), WATER_EDGE - HANGAR_FROM_WATER)
        result.append((name, hx, hy, math.atan2(-uy, -ux)))
    return result


def shipyard_spawn(name, distance=330):
    """The water point a new ship goes to (the shipyard's natural rally point, 330 out of the hangar)."""
    for shipyard, x, y, angle in shipyards():
        if shipyard == name:
            return x - distance * math.cos(angle), y - distance * math.sin(angle)
    raise KeyError(name)


def beaches():
    """((x, y) on the coast, (outward normal, inland length)) of each beach."""
    global _BEACHES
    if _BEACHES is None:
        spots = []
        for number in sorted(BASE_ANGLES):
            direction = unit(BASE_ANGLES[number] + BEACH_TURN)
            spots.append((add(lobe_centre(number), direction, LOBE_RADIUS), (direction, BASE_BEACH_IN)))
        for angle in PLATEAU_ANGLES:
            direction = unit(angle)
            spots.append((add(CENTER, direction, CITY_RADIUS), (direction, CITY_BEACH_IN)))
        _BEACHES = spots
    return _BEACHES


def plateau_centre(angle):
    return add(CENTER, unit(angle), PLATEAU_DISTANCE)


def plateau_point(angle, u, v):
    """A plateau's local point (u across, v outward) in world units."""
    ox, oy = unit(angle)
    cx, cy = plateau_centre(angle)
    return cx + v * ox - u * oy, cy + v * oy + u * ox


def plateau_excess(angle, x, y):
    """How far (x, y) lies outside the plateau's flat top (0 on it)."""
    ox, oy = unit(angle)
    cx, cy = plateau_centre(angle)
    v = (x - cx) * ox + (y - cy) * oy
    u = -(x - cx) * oy + (y - cy) * ox
    return math.hypot(max(abs(u) - PLATEAU_HALF, 0.0), max(abs(v) - PLATEAU_HALF, 0.0))


def starts():
    return {number: lobe_centre(number) for number in BASE_ANGLES}


def base_derricks(number):
    inward = BASE_ANGLES[number] + 180
    return [add(lobe_centre(number), unit(inward + turn), distance) for turn, distance in BASE_DERRICKS]


def derricks():
    spots = []
    for number in sorted(BASE_ANGLES):
        spots += base_derricks(number)
    for angle in PLATEAU_ANGLES:
        spots += [plateau_point(angle, u, v) for u, v in PLATEAU_DERRICKS]
    return spots


def supply_docks():
    turn, distance = SUPPLY_DOCK
    return [add(lobe_centre(number), unit(BASE_ANGLES[number] + turn), distance) for number in sorted(BASE_ANGLES)]


def ring_next(number):
    """The base clockwise next to `number` (1 south-west, then clockwise)."""
    return number % 6 + 1


def bay_mouth(number):
    """The open water off the mouth of the bay between base `number` and the next one clockwise."""
    a, b = BASE_ANGLES[number], BASE_ANGLES[ring_next(number)]
    middle = a + ((b - a + 180) % 360 - 180) / 2
    return add(CENTER, unit(middle), BASE_DISTANCE + LOBE_RADIUS + 120)


def sea_points(number):
    """Three water points off a base's lobe (outward, and 60 degrees to each side), 230 from its coast."""
    angle = BASE_ANGLES[number]
    return [add(lobe_centre(number), unit(angle + turn), LOBE_RADIUS + 230) for turn in (-60, 0, 60)]


# Heights.

def ground_height(x, y):
    distance = island_sdf(x, y)
    if distance <= 0:
        height = LAND
    elif distance >= CLIFF:
        height = SEA_BED
    else:
        height = LAND - (LAND - SEA_BED) * distance / CLIFF
    for (bx, by), ((nx, ny), inland) in beaches():
        # Across the beach: within its half width the ramp, its sides a cliff down to it (as terrain.ramp makes it).
        if abs(-(x - bx) * ny + (y - by) * nx) > BEACH_HALF:
            continue
        out = (x - bx) * nx + (y - by) * ny
        if -inland <= out <= BEACH_OUT:
            height = LAND - (LAND - SEA_BED) * (out + inland) / (inland + BEACH_OUT)
    if distance < 0:
        for angle in PLATEAU_ANGLES:
            excess = plateau_excess(angle, x, y)
            if excess < PLATEAU_SLOPE:
                height = max(height, PLATEAU_HEIGHT - (PLATEAU_HEIGHT - LAND) * excess / PLATEAU_SLOPE)
        height += roll(x, y)
    return round(height / HEIGHT_STEP) * HEIGHT_STEP


def roll(x, y):
    """A gentle roll of the lobes' and causeways' open ground (0..2), none in the city, near a start, a coast's beach
    or shipyard, or a derrick (Hormuz's dressing rule: base areas stay buildable)."""
    if math.hypot(x - CENTER[0], y - CENTER[1]) < CITY_RADIUS + 40:
        return 0.0
    weight = (-island_sdf(x, y, with_wobble=False) - 80) / 120
    for sx, sy in list(starts().values()):
        weight = min(weight, (math.hypot(x - sx, y - sy) - 260) / 150)
    for sx, sy in derricks() + supply_docks():
        weight = min(weight, (math.hypot(x - sx, y - sy) - 110) / 80)
    for name, sx, sy, _ in shipyards():
        weight = min(weight, (math.hypot(x - sx, y - sy) - 220) / 100)
    weight = max(0.0, min(1.0, weight))
    if weight == 0:
        return 0.0
    bump = 1.0 + 0.7 * math.sin(x / 83.0 + 1.1) * math.cos(y / 71.0 - 0.3) + 0.5 * math.sin((x - 2 * y) / 57.0)
    return weight * max(0.0, bump)


def height_grid():
    x0 = y0 = -BORDER_CELLS * 10
    count = SIZE // 10 + 2 * BORDER_CELLS + 1
    values = []
    for row in range(count):
        y = y0 + row * 10
        for column in range(count):
            values.append(ground_height(x0 + column * 10, y))
    return x0, y0, count, count, values


# Outlines (for paint and areas): star-shaped from their centres.

def lobe_outline(number, grow=0.0, count=64):
    cx, cy = lobe_centre(number)
    ux, uy = shipyard_direction(number)
    result = []
    for index in range(count):
        angle = 2 * math.pi * index / count
        dx, dy = math.cos(angle), math.sin(angle)
        radius = LOBE_RADIUS + grow
        facing = dx * ux + dy * uy
        if facing > 0:
            radius = min(radius, (LOBE_CHORD + grow) / facing)
        result.append((cx + dx * radius, cy + dy * radius))
    return result


def disk_outline(grow=0.0, count=96, radius=CITY_RADIUS, chord=CITY_CHORD):
    result = []
    for index in range(count):
        angle = 2 * math.pi * index / count
        dx, dy = math.cos(angle), math.sin(angle)
        r = radius + grow
        for chord_angle in CITY_SHIPYARD_ANGLES:
            ux, uy = unit(chord_angle)
            facing = dx * ux + dy * uy
            if facing > 0:
                r = min(r, (chord + grow) / facing)
        result.append((CENTER[0] + dx * r, CENTER[1] + dy * r))
    return result


def causeway_outline(number, grow=0.0, start=CAUSEWAY_FROM, end=BASE_DISTANCE):
    ux, uy = unit(BASE_ANGLES[number])
    px, py = -uy, ux
    half = CAUSEWAY_HALF + grow
    a = add(CENTER, (ux, uy), start)
    b = add(CENTER, (ux, uy), end)
    return [(a[0] + px * half, a[1] + py * half), (b[0] + px * half, b[1] + py * half),
            (b[0] - px * half, b[1] - py * half), (a[0] - px * half, a[1] - py * half)]


def land_outlines(grow=0.0):
    shapes = [disk_outline(grow)]
    shapes += [causeway_outline(number, grow) for number in sorted(BASE_ANGLES)]
    shapes += [lobe_outline(number, grow) for number in sorted(BASE_ANGLES)]
    return shapes


def plateau_outline(angle, half, count=None):
    return [plateau_point(angle, u, v) for u, v in ((-half, -half), (half, -half), (half, half), (-half, half))]


def beach_rect(spot, inland, out):
    (bx, by), ((nx, ny), _) = spot
    tx, ty = -ny, nx
    half = BEACH_HALF + 10
    return [(bx - tx * half - nx * inland, by - ty * half - ny * inland),
            (bx + tx * half - nx * inland, by + ty * half - ny * inland),
            (bx + tx * half + nx * out, by + ty * half + ny * out),
            (bx - tx * half + nx * out, by - ty * half + ny * out)]


def perimeters(number):
    """InnerPerimeter<n>: the base (the lobe inside its coast); OuterPerimeter<n>: the lobe, the water round it and the
    outer half of its causeway (the computer's stock scripts read them as [Skirmish]MyInnerPerimeter / ...Outer...)."""
    cx, cy = lobe_centre(number)
    ux, uy = shipyard_direction(number)
    inner = []
    for index in range(40):
        angle = 2 * math.pi * index / 40
        dx, dy = math.cos(angle), math.sin(angle)
        radius = INNER_RADIUS
        facing = dx * ux + dy * uy
        if facing > 0:
            radius = min(radius, INNER_CHORD / facing)
        inner.append((cx + dx * radius, cy + dy * radius))
    outer = [(cx + OUTER_RADIUS * math.cos(2 * math.pi * i / 40), cy + OUTER_RADIUS * math.sin(2 * math.pi * i / 40))
             for i in range(40)]
    return inner, outer


# The city.

def avenue_lines():
    """The clear streets: from the square out along each causeway (to its lobe), and to each city shipyard."""
    lines = []
    for number in sorted(BASE_ANGLES):
        ux, uy = unit(BASE_ANGLES[number])
        lines.append((add(CENTER, (ux, uy), 0), add(CENTER, (ux, uy), BASE_DISTANCE - 300), 60))
    for angle in CITY_SHIPYARD_ANGLES:
        ux, uy = unit(angle)
        lines.append((add(CENTER, (ux, uy), 0), add(CENTER, (ux, uy), CITY_CHORD - 230), 45))
    return lines


def segment_distance(x, y, a, b):
    ax, ay = a
    bx, by = b
    length2 = (bx - ax) ** 2 + (by - ay) ** 2
    t = max(0.0, min(1.0, ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / length2))
    return math.hypot(x - ax - t * (bx - ax), y - ay - t * (by - ay))


def city_buildings():
    """The low city's garrisonable buildings (template, x, y, angle): first rows along both sides of every avenue, each
    facing it, then the blocks between filled; off the plateaus, the square, the shipyards' quays, the beaches and a
    coast road; a street (STREET_GAP) between any two. Deterministic."""
    chooser = random.Random(1961)
    placed = []
    lines = avenue_lines()
    quays = [(x, y) for name, x, y, _ in shipyards() if name.startswith("ShipyardCity")]

    def fits(x, y, size):
        if disk_sdf(x, y) > -(size + 70):
            return False
        if math.hypot(x - CENTER[0], y - CENTER[1]) < SQUARE_RADIUS + size + 30:
            return False
        if any(plateau_excess(angle, x, y) < PLATEAU_SLOPE + size + 10 for angle in PLATEAU_ANGLES):
            return False
        if any(segment_distance(x, y, a, b) < half + 0.8 * size for a, b, half in lines):
            return False
        if any(math.hypot(x - qx, y - qy) < 190 + size for qx, qy in quays):
            return False
        if any(segment_distance(x, y, *beach_rect(spot, 200, 0)[0:2]) < 40 + size for spot in beaches()):
            return False
        return all(math.hypot(x - px, y - py) >= size + other + STREET_GAP for _, px, py, _, other in placed)

    # 1. The street fronts: every 10 units along each side of each avenue, the next building that fits there.
    for a, b, half in lines:
        length = math.hypot(b[0] - a[0], b[1] - a[1])
        ux, uy = (b[0] - a[0]) / length, (b[1] - a[1]) / length
        for side in (-1, 1):
            step = SQUARE_RADIUS + 40
            while step < min(length, CITY_RADIUS):
                template, size = chooser.choice(LOW_CITY_BUILDINGS)
                offset = half + 0.8 * size + 4
                x = a[0] + ux * step - uy * side * offset
                y = a[1] + uy * step + ux * side * offset
                if fits(x, y, size):
                    placed.append((template, x, y, math.atan2(uy * side, -ux * side), size))
                    step += 2 * size + STREET_GAP
                else:
                    step += 10
    # 2. The blocks between.
    candidates = []
    for gx in range(int(CENTER[0] - CITY_RADIUS), int(CENTER[0] + CITY_RADIUS), 20):
        for gy in range(int(CENTER[1] - CITY_RADIUS), int(CENTER[1] + CITY_RADIUS), 20):
            candidates.append((gx + chooser.uniform(-6, 6), gy + chooser.uniform(-6, 6)))
    chooser.shuffle(candidates)
    for x, y in candidates:
        template, size = chooser.choice(LOW_CITY_BUILDINGS)
        if fits(x, y, size):
            # Facing the middle (its front on the street towards the square).
            angle = math.atan2(CENTER[1] - y, CENTER[0] - x)
            placed.append((template, x, y, round(angle / (math.pi / 6)) * (math.pi / 6), size))
    return [(template, x, y, angle) for template, x, y, angle, _ in placed]


def plateau_buildings():
    result = []
    for angle in PLATEAU_ANGLES:
        facing = math.radians(angle + 180)  # towards the middle
        for template, u, v in PLATEAU_BUILDINGS:
            x, y = plateau_point(angle, u, v)
            result.append((template, x, y, facing))
    return result


def dressing():
    """Palms along the coasts, shrub clumps on the lobes and causeways (only what a building clears: SHRUBBERY), street
    lamps along the avenues, a little street clutter in the city. Deterministic."""
    chooser = random.Random(1959)
    objects = []
    keep_clear = [(x, y, 170) for x, y in starts().values()]
    keep_clear += [(x, y, 230) for _, x, y, _ in shipyards()]
    keep_clear += [(x, y, 90) for x, y in derricks() + supply_docks()]
    keep_clear += [(bx, by, 200) for (bx, by), _ in beaches()]
    keep_clear.append((CENTER[0], CENTER[1], CITY_RADIUS + 60))

    def free(x, y, spacing):
        if not (40 <= x <= SIZE - 40 and 40 <= y <= SIZE - 40):
            return False
        if island_sdf(x, y, with_wobble=False) > -35:
            return False
        if any(math.hypot(x - cx, y - cy) < radius for cx, cy, radius in keep_clear):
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

    # Palms along every coast (a ring just inside each lobe's and causeway's coast).
    for shape in [lobe_outline(number, -70, 90) for number in sorted(BASE_ANGLES)]:
        for index, (x, y) in enumerate(shape):
            if index % 3 == 0:
                clump(PALMS, (x, y), chooser.randint(1, 3), 35, 28)
    for number in sorted(BASE_ANGLES):
        corners = causeway_outline(number, -45, CITY_RADIUS + 80, BASE_DISTANCE - LOBE_RADIUS)
        for a, b in ((corners[0], corners[1]), (corners[3], corners[2])):
            for t in (0.15, 0.5, 0.85):
                clump(PALMS, (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t), 2, 25, 28)
    # Shrub clumps on each lobe, outside the start's surroundings.
    for number in sorted(BASE_ANGLES):
        cx, cy = lobe_centre(number)
        for index in range(10):
            angle = 2 * math.pi * index / 10 + chooser.uniform(-0.2, 0.2)
            distance = chooser.uniform(200, 420)
            clump(SHRUBS, (cx + distance * math.cos(angle), cy + distance * math.sin(angle)), chooser.randint(2, 4), 40)
    # The city: lamps along both sides of each avenue, clutter by the square.
    city = []
    for a, b, half in avenue_lines():
        length = math.hypot(b[0] - a[0], b[1] - a[1])
        ux, uy = (b[0] - a[0]) / length, (b[1] - a[1]) / length
        for step in range(int(SQUARE_RADIUS + 40), int(min(length, CITY_RADIUS - 60)), 110):
            for side in (-1, 1):
                x = a[0] + ux * step - uy * side * (half - 20)
                y = a[1] + uy * step + ux * side * (half - 20)
                if disk_sdf(x, y) < -40 and all(plateau_excess(angle, x, y) > PLATEAU_SLOPE + 10 for angle in PLATEAU_ANGLES):
                    city.append((STREET_LAMP, x, y, math.atan2(uy, ux)))
    for index in range(12):
        angle = 2 * math.pi * index / 12 + 0.13
        x, y = add(CENTER, (math.cos(angle), math.sin(angle)), SQUARE_RADIUS - 25)
        if any(math.hypot(x - CENTER[0] - dx, y - CENTER[1] - dy) < 55 for dx, dy in BUNKERS):
            continue
        city.append((CITY_CLUTTER[index % len(CITY_CLUTTER)], x, y, angle + math.pi))
    return objects, city


# The map.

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

    # 2. Every height sample (the island, its cliffs, the beaches, the plateaus, the roll).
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

    # 4. Textures: the sea bed deep and shallow, the cliffs, the land, the beaches, the city.
    agent.command("terrain.paint", "polygon:" + hormuz.points(sea), DEEP)
    for shape in land_outlines(70):
        agent.command("terrain.paint", "polygon:" + hormuz.points(shape), SHALLOW)
    for shape in land_outlines(24):
        agent.command("terrain.paint", "polygon:" + hormuz.points(shape), CLIFF_TEXTURE)
    for shape in land_outlines(-8):
        agent.command("terrain.paint", "polygon:" + hormuz.points(shape), GRASS)
    chooser = random.Random(1962)
    for number in sorted(BASE_ANGLES):
        cx, cy = lobe_centre(number)
        for index in range(5):
            angle = chooser.uniform(0, 2 * math.pi)
            distance = chooser.uniform(150, 360)
            spot = (cx + distance * math.cos(angle), cy + distance * math.sin(angle))
            agent.command("terrain.paint", "polygon:" + hormuz.points(
                hormuz.blob(chooser, spot, chooser.uniform(80, 150))), chooser.choice(GRASS_PATCHES))
    agent.command("terrain.paint", "polygon:" + hormuz.points(disk_outline(-30)), CITY_GROUND)
    for angle in PLATEAU_ANGLES:
        agent.command("terrain.paint", "polygon:" + hormuz.points(plateau_outline(angle, PLATEAU_HALF + PLATEAU_SLOPE)),
                      "GrassMediumType27olive")
        agent.command("terrain.paint", "polygon:" + hormuz.points(plateau_outline(angle, PLATEAU_HALF + 10)), PLATEAU_TOP)
    for a, b, half in avenue_lines():
        end = add(a, ((b[0] - a[0]) / math.hypot(b[0] - a[0], b[1] - a[1]), (b[1] - a[1]) / math.hypot(b[0] - a[0], b[1] - a[1])),
                  min(math.hypot(b[0] - a[0], b[1] - a[1]), CITY_RADIUS + 40))
        agent.command("terrain.paint", "path:%d;%s" % (half + 10, hormuz.points([a, end])), AVENUE)
    for number in sorted(BASE_ANGLES):  # a dirt road on each causeway into the base
        ux, uy = unit(BASE_ANGLES[number])
        agent.command("terrain.paint", "path:40;%s" % hormuz.points(
            [add(CENTER, (ux, uy), CITY_RADIUS + 20), add(CENTER, (ux, uy), BASE_DISTANCE - 250)]), CAUSEWAY_ROAD)
    agent.command("terrain.paint", "disc:%d,%d,%d" % (CENTER[0], CENTER[1], SQUARE_RADIUS), SQUARE)
    for spot in beaches():
        agent.command("terrain.paint", "polygon:" + hormuz.points(beach_rect(spot, spot[1][1] + 20, 30)), BEACH_SAND)
    for x, y in derricks():
        agent.command("terrain.paint", "disc:%d,%d,55" % (x, y), DERRICK_PAD)
    # The stretched cliff texture on the slopes: a click on the cliff of each lobe's far side and of the city's coast.
    for number in sorted(BASE_ANGLES):
        x, y = add(lobe_centre(number), unit(BASE_ANGLES[number]), LOBE_RADIUS + 8)
        agent.command("terrain.cliff_texture", "%d,%d" % (x, y))

    # 5. The map's own objects (the shipyard and its ships) and strings.
    with open(os.path.join(SHIPYARD, "map.ini"), encoding="utf-8") as source:
        map_ini = source.read()
    test_ini = os.path.splitext(test_scripts)[0] + ".ini" if test_scripts else None
    if test_ini and os.path.exists(test_ini):
        with open(test_ini, encoding="utf-8") as source:
            map_ini += "\n" + source.read()
    agent.command("map.ini.set", map_ini)
    for label, text in hormuz.strings(os.path.join(SHIPYARD, "map.str")) + hormuz.strings(os.path.join(HERE, "map.str")):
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
    for index, (x, y) in enumerate(derricks()):
        place("TechOilDerrick", x, y, 0.0)
    for number, (x, y) in zip(sorted(BASE_ANGLES), supply_docks()):
        place("SupplyDock", x, y, math.radians(BASE_ANGLES[number]))
    for index, (dx, dy) in enumerate(PADS):
        place("TechReinforcementPad", CENTER[0] + dx, CENTER[1] + dy, math.pi / 2, "ReinforcementPad%d" % (index + 1))
    for index, (dx, dy) in enumerate(BUNKERS):
        place("CivilianBunker01", CENTER[0] + dx, CENTER[1] + dy, math.atan2(dy, dx), "Bunker%d" % (index + 1))
    for template, x, y, angle in plateau_buildings() + city_buildings():
        place(template, x, y, angle)
    nature, city = dressing()
    for template, x, y, angle in nature + city:
        place(template, x, y, angle)
    agent.command("selection.set", "")
    # Waypoints (for scripts and tests): "Sea <n>" on the water off each base, "Sea <n>-<m>" off the mouth of the bay
    # between two neighbouring bases, "City Square" in the square.
    agent.command("placement.waypoint")
    for number in sorted(BASE_ANGLES):
        x, y = sea_points(number)[1]
        agent.command("map.click_right", "%d" % x, "%d" % y, "")
        agent.command("selection.property", "waypointName", "string", "Sea %d" % number)
        agent.command("selection.set", "")
    for number in sorted(BASE_ANGLES):
        x, y = bay_mouth(number)
        agent.command("map.click_right", "%d" % x, "%d" % y, "")
        agent.command("selection.property", "waypointName", "string", "Sea %d-%d" % (number, ring_next(number)))
        agent.command("selection.set", "")
    agent.command("map.click_right", "%d" % CENTER[0], "%d" % (CENTER[1] - 60), "")
    agent.command("selection.property", "waypointName", "string", "City Square")
    agent.command("selection.set", "")
    agent.command("placement.cancel")
    agent.command("placement.object")

    # 7. Areas: the skirmish AI's base areas, the city, the plateaus.
    for number in sorted(BASE_ANGLES):
        inner, outer = perimeters(number)
        agent.command("polygon.create", "InnerPerimeter%d" % number, hormuz.points(inner))
        agent.command("polygon.create", "OuterPerimeter%d" % number, hormuz.points(outer))
    agent.command("polygon.create", "City", hormuz.points(disk_outline(0, 48)))
    for index, angle in enumerate(PLATEAU_ANGLES):
        agent.command("polygon.create", "Plateau %d" % (index + 1), hormuz.points(plateau_outline(angle, PLATEAU_HALF)))

    # 8. The trigger set: the fixed oil price and its display.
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
    print("objects: %d city buildings, %d plateau buildings, %d props" % (
        len(city_buildings()), len(plateau_buildings()), len(nature) + len(city)))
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
