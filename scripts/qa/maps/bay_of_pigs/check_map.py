#!/usr/bin/env python3
"""The checks of run-bay-of-pigs-map-tests-macos.sh on the game's TEST_MAP lines (the geometry from the builder).

    check_map.py points <out file>              the -testMapCells points: every 25 units over the playable map
    check_map.py load-objects                   the -testMapListObjects of the load run (the gameplay objects and the
                                                plateaus' buildings)
    check_map.py scripts <kind> <out>           a test copy's scripts (add_map_scripts.py's form; kinds: sail,
                                                sail-direct, capture, ally-capture, coast-sail, ship-hunt,
                                                shore-attack, unmanned-ship, land-click, fleet-waves), and its own
                                                waypoints in <out>.waypoints.json if it has any
    check_map.py coast-points <out file>        the -testMapCells points of every cell within 45 of a coast
    check_map.py <load|coast|sail|sail-direct|capture|ally-capture|coast-sail|ship-hunt|shore-attack|unmanned-ship|
                 land-click|fleet-waves|six>
                                                <log>  the checks of
                                                that run: PASS / FAIL lines, exit code the failures

The cell checks read the pathfinder's cells the map loaded with (TEST_MAP cell: Pathfinder::classifyMapCell, the
buildings' footprints as obstacles) every 25 units, a flood fill over them:
- the sea: a ship's cells are water cells with water SHIP_CLEARANCE samples (75 units) round them (a channel at least
  175 wide, the battleship's length is 192); from every shipyard's water (its natural rally point) a ship reaches the
  water off every base (three points off each lobe): the sea goes all round the island;
- the land: from every start, ground units reach every other start, the city square and each plateau's top (up its
  ramp);
- the coast at full resolution (the coast run): an amphibious unit can come ashore round every base.
"""
import json
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_bay_of_pigs_map as bay  # noqa: E402

STRIDE = 25  # (the map is 6000 wide: 240 x 240 points, the -testMapCells argument under the 1 MB ARG_MAX)
SHIP_CLEARANCE = 3
ARRIVED = 250  # a ship this near its waypoint has arrived (the battleship is 192 long; a crowd stops round the point)
SAIL_LEG_SECONDS = 50  # a leg (a base's sea to a bay's mouth) is up to about 1800 long, 45 s at the ship's 40
COAST_BAND = 45
GAMEPLAY = ("EndTechShipyard", "TechOilDerrick", "TechReinforcementPad", "CivilianBunker01", "TechHospital")
BANNED = {"Fountain1", "Fountain2", "EuroHighrise2"}
BUNKER_FLAT = 2.5  # world units: the ground under a bunker varies by this much at most
RAMP_GUARD = 160  # world units from a ramp's foot to its bunker
# The owner's playtest of 15/12/2026, his replay traced: gunboats sailed round a lobe or along a diagonal coast with
# their centre on the beach (0 to 7 from dry land). Each route's straight line cuts a corner of the island; the first is
# a computer gunboat's round the north-east lobe (from 4518,5523 to 5555,4152), the third one's from the city's
# shipyard bay along the coast (3505,2148 to 3253,1883); the second and fourth are their mirrors (the map is point
# symmetric round its centre).
COAST_ROUTES = [((4200, 5420), (5555, 4152)), ((1800, 580), (445, 1848)), ((3498, 2500), (3270, 1810)),
                ((2502, 3500), (2730, 4190))]
COAST_CLEARANCE = 15  # world units from a sailing gunboat's centre to the nearest dry ground (its hull is 20 wide)
COAST_ARRIVED = 120
# A computer player's gunboat hunting (the replay: its hunt took a tank inland, it sailed to the end of the bay between
# the two northern lobes, out of range, and waited): every target of the local player on land is out of reach from the
# water but one gunboat of his on the open sea.
HUNTER = (3525, 5366)  # the mouth of the bay between bases 1 and 2 ("Sea 1-2")
HUNT_TANK = (3356, 3907)  # the replay's tank, 300 inland of that bay's end
HUNT_PREY = (5237, 5237)  # "Sea 2", the open sea off base 2
# The owner's playtest of 17/12/2026 (his replay traced): a ship attacking a target on land that it could shoot only from
# water round the island sailed instead to the water nearest the target, the end of a creek or a bay out of range, and
# stayed there against the shore for minutes (a computer gunboat at the end of the creek south of base 6, 2005,2815);
# infantry ordered across the bay from base 1 to base 6 (the long way round, by the middle) walked to the shore nearest
# the goal and stood there. (unit, template, start, the target's or goal's position)
SHORE_GUNBOAT = ("ShoreGunboat", "EndShipGunboat", (1819, 3201), (1823, 1910))
SHORE_WALKER = ("ShoreWalker", "AmericaInfantryMissileDefender", (2240, 4300), (1300, 3550))
SHORE_GUNBOAT_REACH = 300  # the Gattling's reach and the tank's and the boat's radii, with room
SHORE_STILL_FRAMES = 300  # standing this long (10 s) with the goal far is being stuck
ALLY_GUARDS = (2900, 2500)  # the ally's Red Guards: on the city's land, ShipyardCity2 430 away, the next shipyard 767
ALLY_ORDER_SECONDS = 104.0  # the Red Guards' capture ordered on the neutral ShipyardCity2 (charged at about 97 s), 430 away
ALLY_CAPTURE_SECONDS = 98.0  # the Lotus's capture, done about 13 s later, while they walk (they need about 17 s)
# The owner's playtest of 30/12/2026 (his save 00000053.sav): a gunboat whose crew Jarmen Kell had shot (unmanned, the
# neutral player's) off the shore at 1717,2661; the computer's team "Alert Capture Neutrals" sent its Toxin Rebel to take
# it over, he walked to the shore at 1760,2680 and ran on the spot there for good.
UNMANNED_GUNBOAT = (1717, 2661)
UNMANNED_WALKERS = (1698, 2324)  # on the rebel's way there, 360 inland of the gunboat
UNMANNED_HUMVEE = (1720, 2100)  # an unmanned Humvee on land: a soldier still takes it over
UNMANNED_LAND_BOARDER = (1650, 2100)
UNMANNED_STILL_FRAMES = 150  # running on the spot (MOVING, within 3 of one place) this long (5 s) is being stuck
# The boat audit after that playtest: a player's ships ordered to a point on land inland of the bay between bases 1 and 2
# (a right click on the shore) sailed to the bay's end and the battleship stopped with its centre on the beach.
LAND_CLICK = (4600, 4600)
LAND_CLICK_SHIPS = (("LandClickBattleship", "EndShipBattleship", (4999, 5474)),
                    ("LandClickGunboat", "EndShipGunboat", (5150, 5300)))
LAND_CLICK_STILL_FRAMES = 300  # stopped: no move over 3 in the last 10 s
# The owner's playtest of 30/12/2026: the computer's battleship hunted once, right after it was built, and then stood at
# its shipyard for 10 minutes. The computer player1 at start 4 gets that base's shipyard at the start; the local
# player's only own object is an indestructible Power Plant on the plateau top south-west of the middle (out of every
# ship's reach: the computer cannot win, its ships have nothing to hunt but what comes on the sea); unarmed transports
# of his come on the open sea one after another, each far from the last and out of sight of the computer's idle ships
# (name, position, second it comes; the last two after the computer's ships are all built and idle). Its ships must go
# after each, as its tanks go on each attack wave of the stock skirmish scripts.
FLEET_SHIPYARD = "ShipyardBase4"
FLEET_KEEPER = (2300, 2300)  # the plateau top 600 from the nearest coast
FLEET_PREYS = (("FleetPrey1", (5336, 2030), 5), ("FleetPrey2", (4673, 1327), 450), ("FleetPrey3", (5366, 3525), 660))
FLEET_PREY = "EndShipTransport"
FLEET_PREY_NEAR = 150  # a transport this near a prey's spot is that prey (they stand still)
FLEET_SHIP_NEAR = 700  # a computer ship this near a prey when it is gone sank it (the battleship's reach is 525)

failures = 0


def report(ok, text):
    global failures
    print("%s  %s" % ("PASS" if ok else "FAIL", text))
    failures += not ok


def sample(x, y):
    return int(x) // STRIDE, int(y) // STRIDE


def points():
    result = []
    for row in range(bay.SIZE // STRIDE):
        for column in range(bay.SIZE // STRIDE):
            result.append("%d,%d" % (column * STRIDE + 5, row * STRIDE + 5))
    return ";".join(result)


def read(log):
    objects, cells, lines = [], {}, []
    for line in open(log, encoding="latin-1"):
        if not line.startswith("TEST_MAP "):
            continue
        line = line.rstrip("\n")
        lines.append(line)
        if line.startswith("TEST_MAP list_object "):
            fields = dict(re.findall(r"(\w+)=('[^']*'|\S+)", line[len("TEST_MAP list_object "):]))
            fields = {k: v.strip("'") for k, v in fields.items()}
            for key in ("x", "y", "z"):
                fields[key] = float(fields[key])
            objects.append(fields)
        elif line.startswith("TEST_MAP cell ") and " cell=" in line:
            x, y = (float(v) for v in re.search(r" x=(\S+) y=(\S+) ", line).groups())
            cells[sample(x, y)] = (" ground_locomotor=yes " in line, line.endswith(" water_locomotor=yes"))
    return objects, cells, lines


def flood(start, passable):
    todo, seen = [start], {start}
    while todo:
        x, y = todo.pop()
        for neighbour in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if neighbour not in seen and neighbour in passable:
                seen.add(neighbour)
                todo.append(neighbour)
    return seen


def nearest(point, passable, reach=7):
    sx, sy = sample(*point)
    best = None
    for radius in range(0, reach + 1):
        for dx in range(-radius, radius + 1):
            for dy in range(-radius, radius + 1):
                if (sx + dx, sy + dy) in passable:
                    distance = dx * dx + dy * dy
                    if best is None or distance < best[0]:
                        best = (distance, (sx + dx, sy + dy))
        if best:
            return best[1]
    return None


def of(objects, template, player=None):
    return [o for o in objects if o["template"] == template and (player is None or o["player_name"] == player)]


def check_load(log):
    objects, cells, lines = read(log)
    report(any(" mode=skirmish positions=6 " in l for l in lines) and
           any(l.startswith("TEST_MAP map_name ") and "'Bay of Pigs (6)'" in l for l in lines),
           "six start positions, \"Bay of Pigs (6)\" in the list")
    report(any(l.startswith("TEST_MAP end_triggers active=yes triggers=0 ") and l.endswith("missing_functions=-")
               for l in lines) and not [l for l in lines if l.startswith("TEST_MAP trigger ")],
           "the trigger set compiled and runs: no trigger (only the fixed price), no missing function")
    deposits = [l for l in lines if l.startswith("TEST_MAP deposit_amount type=TechOilDerrick ")]
    report(deposits and all(" amount=200 " in l for l in deposits), "a derrick pays a fixed $200 a deposit: %s" % deposits)
    displays = [l for l in lines if l.startswith("TEST_MAP oil_income_display ")]
    report(not displays, "no oil income display on screen (the price is fixed): %s" % (displays or "none"))
    report(not [l for l in lines if l.startswith("TEST_MAP list_text ") and not l.endswith(" found=yes")],
           "every listed object's name, buttons and tooltips found in the strings (not MISSING)")
    counts = {t: len(of(objects, t)) for t in GAMEPLAY}
    expected = {"EndTechShipyard": len(bay.shipyards()), "TechOilDerrick": len(bay.derricks()),
                "TechReinforcementPad": len(bay.PADS), "CivilianBunker01": len(bay.bunkers()),
                "TechHospital": len(bay.HOSPITAL_SPOTS)}
    gameplay = [o for o in objects if o["template"] in expected]
    report(counts == expected and all(o["player"] == "0" for o in gameplay),
           "%(EndTechShipyard)d shipyards, %(TechOilDerrick)d derricks, %(TechReinforcementPad)d Reinforcement Pads, "
           "%(CivilianBunker01)d bunkers, %(TechHospital)d Tech Hospitals, all the neutral player's" % expected +
           " (on the map: %s)" % counts)
    check_layout(objects)
    tops = [o for o in objects if bay.on_plateau(o["x"], o["y"], 0.5)]
    report(len(tops) == len(bay.plateau_objects()) and all(o["z"] >= 50 for o in tops),
           "every plateau's buildings and derricks stand on its top (z 50 or more): %d of %d, heights %s"
           % (len(tops), len(bay.plateau_objects()), sorted({round(o["z"]) for o in tops})))
    report(len(cells) >= (bay.SIZE // STRIDE) ** 2, "the pathfinder's cells read every %d units (%d)" % (STRIDE, len(cells)))

    water = {cell for cell, (_, w) in cells.items() if w}
    ground = {cell for cell, (g, _) in cells.items() if g}
    ship = {(x, y) for x, y in water if all((x + dx, y + dy) in water for dx in range(-SHIP_CLEARANCE, SHIP_CLEARANCE + 1)
                                           for dy in range(-SHIP_CLEARANCE, SHIP_CLEARANCE + 1))}
    seas = {number: [nearest(p, ship, 1) for p in bay.sea_points(number)] for number in bay.BASES}
    missing = []
    for name, _, _, _ in bay.shipyards():
        start = nearest(bay.shipyard_spawn(name), ship, 1)
        reached = flood(start, ship) if start else set()
        for number, targets in seas.items():
            if not all(target is not None and target in reached for target in targets):
                missing.append("%s->base %d" % (name, number))
    report(not missing, "a ship (a channel 175 wide or more) sails from every shipyard's water to the water off every "
           "base (3 points off each lobe): %s" % (missing or "all %d shipyards x 6 bases" % len(bay.shipyards())))

    starts = bay.starts()
    goals = {"start %d" % n: p for n, p in starts.items()}
    goals["the city square"] = bay.city_square()
    for index, point in enumerate(bay.plateau_goals()):
        goals["plateau %d" % (index + 1)] = point
    missing = []
    for number, point in starts.items():
        reached = flood(nearest(point, ground), ground)
        for name, goal in goals.items():
            if nearest(goal, ground) not in reached:
                missing.append("start %d->%s" % (number, name))
    report(not missing, "on foot from every start to every other start, the city square and each plateau's top: %s"
           % (missing or "all reached"))



def point_mirror(x, y):
    """A world point reflected through the map's middle."""
    return 2 * bay.CENTER[0] - x, 2 * bay.CENTER[1] - y


def angle_of(row):
    return float(row["exact"].split(",")[3])


def angle_difference(a, b):
    return abs((a - b + math.pi) % (2 * math.pi) - math.pi)


def check_layout(objects):
    """The owner's playtest of 15/12/2026: bunkers on flat ground and at the foot of every derrick plateau's ramp, two
    Tech Hospitals and the two Reinforcement Pads point symmetric (position and facing), no fountain in the middle, no
    building whose model is drawn wrong."""
    bunker_rows = of(objects, "CivilianBunker01")
    uneven = []
    for row in bunker_rows:
        heights = [bay.ground_height(row["x"] + dx, row["y"] + dy) for dx in range(-40, 41, 10)
                   for dy in range(-40, 41, 10)]
        if max(heights) - min(heights) > BUNKER_FLAT or abs(row["z"] - bay.ground_height(row["x"], row["y"])) > 1.5:
            uneven.append("%s at %.0f,%.0f: ground %.1f-%.1f, z %.1f" % (row["name"], row["x"], row["y"], min(heights),
                                                                          max(heights), row["z"]))
    report(bunker_rows and not uneven, "every bunker stands on flat ground (the ground under it, 80 x 80, varies by %g "
           "or less; not on a ramp or a slope): %s" % (BUNKER_FLAT, uneven or "all %d" % len(bunker_rows)))
    guarded = []
    unguarded = []
    for axis, low, high, side0, side1 in bay.ALL_RAMPS:
        foot = bay.world((low, (side0 + side1) / 2) if axis == "x" else ((side0 + side1) / 2, low))
        top = bay.world((high, (side0 + side1) / 2) if axis == "x" else ((side0 + side1) / 2, high))
        has_derricks = any(math.hypot(dx - top[0], dy - top[1]) < 900 and bay.on_plateau(dx, dy, 0.5)
                           for dx, dy in bay.derricks())
        if not has_derricks:
            continue
        near = [row for row in bunker_rows if math.hypot(row["x"] - foot[0], row["y"] - foot[1]) < RAMP_GUARD]
        (guarded if near else unguarded).append("%.0f,%.0f" % foot)
    report(guarded and not unguarded, "a bunker at the foot of every ramp up a plateau with derricks (within %d): %d "
           "ramps guarded, unguarded: %s" % (RAMP_GUARD, len(guarded), unguarded or "none"))
    for template, count in (("TechHospital", 2), ("TechReinforcementPad", 2)):
        rows = of(objects, template)
        ok = len(rows) == count
        if ok:
            a, b = rows
            mx, my = point_mirror(a["x"], a["y"])
            ok = math.hypot(mx - b["x"], my - b["y"]) < 3 and \
                abs(angle_difference(angle_of(a), angle_of(b)) - math.pi) < 0.01
        report(ok, "%d %s, point symmetric round the middle (positions and facings): %s" % (
            count, template, ["%.0f,%.0f %.2f" % (r["x"], r["y"], angle_of(r)) for r in rows]))
    hospitals = of(objects, "TechHospital")
    report(all(bay.on_plateau(r["x"], r["y"], 0.5) and r["z"] >= 50 for r in hospitals) and
           len({bay.plateau_main_rects().index(rect) for r in hospitals for rect in bay.plateau_main_rects()[:2]
                if rect[0] <= bay.layout(r["x"], r["y"])[0] <= rect[2] and
                rect[1] <= bay.layout(r["x"], r["y"])[1] <= rect[3]}) == 2,
           "one Tech Hospital on each of the two big central plateaus' tops")
    banned = [o for o in objects if o["template"] in BANNED]
    report(not banned, "no fountain in the middle and no EuroHighrise2 (its model, the base game's only, is drawn "
           "unlit): %s" % (sorted({o["template"] for o in banned}) or "none"))


def load_objects():
    templates = list(GAMEPLAY) + sorted(BANNED)
    templates += sorted({template for template, _, _ in bay.plateau_objects()} - set(templates))
    return ";".join(templates)


def coast_points():
    """Every cell centre (10 units) within COAST_BAND of a coast line, at full resolution."""
    result = []
    for row in range(bay.SIZE // 10):
        y = row * 10 + 5
        for column in range(bay.SIZE // 10):
            x = column * 10 + 5
            if abs(bay.island_sdf(x, y)) < COAST_BAND:
                result.append("%d,%d" % (x, y))
    return ";".join(result)


def check_coast(log):
    """Where an amphibious unit steps between water and land: a ground cell next to a water cell (8 neighbours, full
    resolution). The land is 8 above the water, too little for the engine's cliff (a cell whose corners differ by more
    than 9.8, PATHFIND_CLIFF_SLOPE_LIMIT_F, and none of them under water): the transport lands anywhere on a coast, as
    in Red Alert 2 (and on Hormuz). Each base's coast has such places."""
    fine = {}
    for line in open(log, encoding="latin-1"):
        if line.startswith("TEST_MAP cell ") and " cell=" in line:
            x, y = (float(v) for v in re.search(r" x=(\S+) y=(\S+) ", line).groups())
            fine[(int(x) // 10, int(y) // 10)] = (" ground_locomotor=yes " in line, line.rstrip().endswith(" water_locomotor=yes"))
    report(len(fine) > 10000, "the coast's cells read at full resolution (%d)" % len(fine))
    crossings = [cell for cell, (g, _) in fine.items() if g and any(
        fine.get((cell[0] + dx, cell[1] + dy), (False, False))[1] for dx in (-1, 0, 1) for dy in (-1, 0, 1))]

    lobes = [len([c for c in crossings if bay.in_base_region(number, c[0] * 10 + 5, c[1] * 10 + 5)])
             for number in sorted(bay.BASES)]
    report(all(count >= 100 for count in lobes), "every base can be landed on from the sea along its coast (cells where "
           "an amphibious unit steps from the water onto the land round each lobe): %s" % lobes)


def check_sail(log, direct=False):
    """Every ship must arrive at its route's last waypoint: round the island waypoint by waypoint, or (direct) ordered
    there in one move order."""
    objects, _, lines = read(log)
    misses = []
    for index, (name, first, target) in enumerate(sail_orders()):
        ship = [o for o in objects if o["name"] == "Sail%d" % (index + 1)]
        final = route_of(name, first, target)[-1]
        tx, ty = waypoint_point(final)
        if not ship or math.hypot(ship[0]["x"] - tx, ship[0]["y"] - ty) > ARRIVED:
            misses.append("Sail%d (%s -> %s): %s" % (index + 1, name, final, "%.0f,%.0f%s" % (
                ship[0]["x"], ship[0]["y"], "" if ship[0]["over_water"] == "yes" else " on land") if ship else "gone"))
    if direct:
        # Before 14/12/2026 a ship got no hierarchical path (Pathfinder::processHierarchicalCell): its search across
        # the island ran out of the pathfinder's cells and it stopped at the nearest coast, 1 of 8 arrived.
        report(not misses, "a battleship from each of the %d shipyards' water, ordered once straight to the sea off the "
               "base farthest from it (across the island), sailed round the island there (within %d of the waypoint): "
               "%d of %d arrived; %s" % (len(bay.shipyards()), ARRIVED, len(bay.shipyards()) - len(misses),
                                         len(bay.shipyards()), misses or "all arrived"))
    else:
        report(not misses, "a battleship from each of the %d shipyards' water sailed out to the sea and round the island, "
               "base by base, to the far base's sea (within %d of the waypoint, a little more than the ship's length): %s" % (
                   len(bay.shipyards()), ARRIVED, misses or "all arrived"))
    report(all(o["over_water"] == "yes" for o in objects if o["name"].startswith("Sail")),
           "every battleship on the water")


def check_capture(log):
    objects, _, lines = read(log)
    city = [o for o in of(objects, "EndTechShipyard") if o["name"] == "ShipyardCity2"]
    report(city and city[0]["player_name"] == "player0",
           "the local player's Black Lotus captured the city shipyard ShipyardCity2 (its owner: %s)"
           % (city[0]["player_name"] if city else "-"))
    report(all(o["player"] == "0" for o in of(objects, "EndTechShipyard") if o["name"] != "ShipyardCity2"),
           "every other shipyard is still the neutral player's")


def check_six(log):
    objects, _, lines = read(log)
    held = [o for o in of(objects, "EndTechShipyard") if o["player"] != "0" and o["player_name"] != "player0"]
    ships = [o for o in objects if o["template"].startswith("EndShip") and o["player_name"] not in ("", "player0")]
    report(len(held) >= 1, "the computer players captured shipyards: %s" % sorted(
        "%s:%s" % (o["name"], o["player_name"]) for o in held))
    report(len(ships) >= 1, "the computer players built ships: %d (%s)" % (
        len(ships), sorted({o["template"] for o in ships})))


def read_tracks(log):
    """The -testMapTrackObjects lines: dicts of their fields (frame, x and y as numbers)."""
    tracks = []
    for line in open(log, encoding="latin-1"):
        if not line.startswith("TEST_MAP track_object "):
            continue
        fields = dict(re.findall(r"(\w+)=('[^']*'|\S+)", line[len("TEST_MAP track_object "):].rstrip("\n")))
        fields = {k: v.strip("'") for k, v in fields.items()}
        fields["frame"] = int(fields["frame"])
        fields["x"], fields["y"] = float(fields["x"]), float(fields["y"])
        tracks.append(fields)
    return tracks


def test_waypoints(kind):
    """A test copy's own waypoints ({"name": [x, y]}), or None."""
    if kind == "shore-attack":
        return {SHORE_WALKER[0] + " goal": list(SHORE_WALKER[3])}
    if kind == "coast-sail":
        return {"Coast %d" % (index + 1): list(end) for index, (_, end) in enumerate(COAST_ROUTES)}
    return None


class DryGround:
    """The distance from a point to the nearest dry ground (the builder's heights above the water), within a reach."""

    def __init__(self):
        self.x0, self.y0, self.columns, _, self.values = bay.height_grid()

    def height(self, x, y):
        fx, fy = (x - self.x0) / 10.0, (y - self.y0) / 10.0
        i, j = int(math.floor(fx)), int(math.floor(fy))
        tx, ty = fx - i, fy - j

        def at(column, row):
            return self.values[row * self.columns + column]
        return ((at(i, j) * (1 - tx) + at(i + 1, j) * tx) * (1 - ty) +
                (at(i, j + 1) * (1 - tx) + at(i + 1, j + 1) * tx) * ty)

    def distance(self, x, y, reach=60):
        best = reach
        for dx in range(-reach, reach + 1, 5):
            for dy in range(-reach, reach + 1, 5):
                d = math.hypot(dx, dy)
                if d < best and self.height(x + dx, y + dy) >= bay.WATER:
                    best = d
        return best


def check_coast_sail(log):
    """Each gunboat arrived, and never sailed with its centre nearer dry ground than COAST_CLEARANCE."""
    tracks = read_tracks(log)
    dry = DryGround()
    ids = sorted({t["id"] for t in tracks if t["template"] == "EndShipGunboat"}, key=int)
    report(len(ids) == len(COAST_ROUTES), "the %d gunboats are tracked (%d)" % (len(COAST_ROUTES), len(ids)))
    for track_id in ids:
        samples = sorted((t for t in tracks if t["id"] == track_id), key=lambda t: t["frame"])
        first, last = samples[0], samples[-1]
        route = min(COAST_ROUTES, key=lambda r: math.hypot(first["x"] - r[0][0], first["y"] - r[0][1]))
        end = route[1]
        arrived = math.hypot(last["x"] - end[0], last["y"] - end[1])
        report(arrived <= COAST_ARRIVED, "the gunboat from %s arrived at %s (%.0f away at the end)" % (
            route[0], end, arrived))
        nearest = min(samples, key=lambda t: dry.distance(t["x"], t["y"]))
        clearance = dry.distance(nearest["x"], nearest["y"])
        report(clearance >= COAST_CLEARANCE, "the gunboat from %s to %s kept %d or more from dry ground: nearest %.0f "
               "at frame %d (%.0f,%.0f)" % (route[0], end, COAST_CLEARANCE, clearance, nearest["frame"],
                                            nearest["x"], nearest["y"]))


def check_ship_hunt(log):
    """The computer's hunting gunboat went for the local player's gunboat on the open sea, not to the water nearest his
    targets on land."""
    tracks = read_tracks(log)
    hunter = sorted((t for t in tracks if t["template"] == "EndShipGunboat" and t["player_name"] == "player1"),
                    key=lambda t: t["frame"])
    report(bool(hunter), "the computer's gunboat is tracked")
    if not hunter:
        return
    last = hunter[-1]
    prey = math.hypot(last["x"] - HUNT_PREY[0], last["y"] - HUNT_PREY[1])
    report(prey <= 400, "the hunting gunboat went to the local player's gunboat on the open sea (%.0f from it at the "
           "end, at %.0f,%.0f)" % (prey, last["x"], last["y"]))
    deepest = min(hunter, key=lambda t: t["y"])
    report(deepest["y"] > HUNTER[1] - 300, "it never sailed into the bay towards the tank inland (deepest y %.0f at "
           "frame %d; the bay's end is at y 4205)" % (deepest["y"], deepest["frame"]))


def check_shore_attack(log):
    """The gunboat sailed round to water in its reach of the tank inland and fired at it; the soldier walked the long
    way round the bay and never stood still with his goal far."""
    tracks = read_tracks(log)
    _, _, start, target = SHORE_GUNBOAT
    boat = one_unit(tracks, "EndShipGunboat", start)
    report(bool(boat), "the computer's gunboat is tracked")
    if boat:
        fired = [t for t in boat if "FIRING" in t.get("model_conditions", "") and
                 math.hypot(t["x"] - target[0], t["y"] - target[1]) <= SHORE_GUNBOAT_REACH]
        report(bool(fired), "the gunboat fired at the tank inland from water in its reach (first at frame %s, at %s)" % (
            fired[0]["frame"] if fired else None,
            "%.0f,%.0f" % (fired[0]["x"], fired[0]["y"]) if fired else "-"))
        stuck = still_far(boat, target, SHORE_GUNBOAT_REACH)
        report(not stuck, "it never stayed %d s out of its reach of the tank (the creek's end is 2005,2815): %s" % (
            SHORE_STILL_FRAMES // 30, stuck or "none"))
    _, _, walker_start, goal = SHORE_WALKER
    soldier = one_unit(tracks, "AmericaInfantryMissileDefender", walker_start)
    report(bool(soldier), "the computer's soldier is tracked")
    if soldier:
        last = soldier[-1]
        report(math.hypot(last["x"] - walker_start[0], last["y"] - walker_start[1]) > 800,
               "the soldier walked off the shore of base 1 (at %.0f,%.0f at the end)" % (last["x"], last["y"]))
        stuck = still_far(soldier, goal, 150)
        report(not stuck, "he never stood still %d s far from his goal: %s" % (SHORE_STILL_FRAMES // 30,
                                                                             stuck or "none"))


def running_on_the_spot(track):
    """The first stretch of UNMANNED_STILL_FRAMES or more a tracked unit's model showed MOVING within 3 of one place, as
    text (or None)."""
    first = None
    for sample in track:
        moving = "MOVING" in sample.get("model_conditions", "").split("+") and sample.get("contained") == "no"
        if moving and first is not None and math.hypot(sample["x"] - first["x"], sample["y"] - first["y"]) < 3:
            if sample["frame"] - first["frame"] >= UNMANNED_STILL_FRAMES:
                return "frames %d-%d at %.0f,%.0f" % (first["frame"], sample["frame"], first["x"], first["y"])
            continue
        first = sample if moving else None
    return None


def check_unmanned_ship(log):
    """No soldier sent to take over the unmanned gunboat afloat runs on the spot on the shore; a soldier still takes over
    an unmanned Humvee on land."""
    tracks = read_tracks(log)
    boat = [t for t in tracks if t["template"] == "EndShipGunboat" and
            math.hypot(t["x"] - UNMANNED_GUNBOAT[0], t["y"] - UNMANNED_GUNBOAT[1]) < 30]
    report(bool(boat) and all(t["player_name"] == "" for t in boat),
           "the gunboat off the shore is unmanned (the neutral player's) all the run (%d samples)" % len(boat))
    soldiers = sorted({t["id"] for t in tracks if t["template"] == "GLAInfantryRebel" and t["frame"] <= 30 and
                       math.hypot(t["x"] - UNMANNED_WALKERS[0], t["y"] - UNMANNED_WALKERS[1]) < 60}, key=int)
    report(len(soldiers) == 3, "the three rebels sent to the gunboat are tracked (%d)" % len(soldiers))
    for soldier_id in soldiers:
        track = sorted((t for t in tracks if t["id"] == soldier_id), key=lambda t: t["frame"])
        stuck = running_on_the_spot(track)
        report(not stuck, "the rebel %s never ran on the spot %d s (the shore nearest the gunboat is 1760,2680): %s" % (
            soldier_id, UNMANNED_STILL_FRAMES // 30, stuck or "none"))
    humvee = sorted((t for t in tracks if t["template"] == "AmericaVehicleHumvee" and
                     math.hypot(t["x"] - UNMANNED_HUMVEE[0], t["y"] - UNMANNED_HUMVEE[1]) < 200),
                    key=lambda t: t["frame"])
    unmanned = [t for t in humvee if 600 < t["frame"] <= 900]
    report(bool(unmanned) and unmanned[0]["player_name"] == "" and humvee[-1]["player_name"] == "player0",
           "the rebel on land took over the Humvee made unmanned at 20 s (its owner %s at 30 s, %s at the end)" % (
               unmanned[0]["player_name"] if unmanned else None, humvee[-1]["player_name"] if humvee else None))


def check_fleet_waves(log):
    """The computer's ships sank each of the local player's transports that came on the sea, one after another: not
    only the first, which they hunted when built."""
    tracks = read_tracks(log)
    if not tracks:
        report(False, "the objects are tracked")
        return
    last_frame = max(t["frame"] for t in tracks)
    fleet = [t for t in tracks if t["player_name"] == "player1" and t["template"] in ("EndShipGunboat", "EndShipBattleship")]
    report(bool(fleet), "the computer built ships (%d of them)" % len({t["id"] for t in fleet}))
    sunk = 0
    for name, (x, y), second in FLEET_PREYS:
        ids = {t["id"] for t in tracks if t["template"] == FLEET_PREY and t["player_name"] != "player1" and
               math.hypot(t["x"] - x, t["y"] - y) <= FLEET_PREY_NEAR}
        prey = sorted((t for t in tracks if t["id"] in ids), key=lambda t: t["frame"])
        if not prey:
            report(False, "%s came at %d s on the sea at %d,%d (tracked)" % (name, second, x, y))
            continue
        gone = prey[-1]["frame"]
        if gone >= last_frame:
            report(False, "%s (came at %d s at %d,%d) was sunk by the computer's ships: still afloat at the end "
                   "(frame %d)" % (name, second, x, y, last_frame))
            continue
        near = [t for t in fleet if abs(t["frame"] - gone) <= 30 and math.hypot(t["x"] - x, t["y"] - y) <= FLEET_SHIP_NEAR]
        report(bool(near), "%s (came at %d s at %d,%d) was sunk by the computer's ships: gone at frame %d (%.0f s), "
               "computer ships near it then: %s" % (name, second, x, y, gone, gone / 30.0,
                                                    sorted({"%s %s" % (t["template"], t["id"]) for t in near}) or "none"))
        sunk += bool(near)
    report(sunk == len(FLEET_PREYS), "the computer's ships attacked %d times, one per transport that came (%d of %d sunk)" %
           (sunk, sunk, len(FLEET_PREYS)))


def check_land_click(log):
    """Each ship ordered to the point on land stopped on the water off the shore, its centre COAST_CLEARANCE or more
    from dry ground, nearer the point than it started."""
    tracks = read_tracks(log)
    dry = DryGround()
    for name, template, start in LAND_CLICK_SHIPS:
        placed = [t for t in tracks if t["template"] == template and t["frame"] <= 30 and
                  math.hypot(t["x"] - start[0], t["y"] - start[1]) < 20]
        report(bool(placed), "%s is tracked" % name)
        if not placed:
            continue
        track = sorted((t for t in tracks if t["id"] == placed[0]["id"]), key=lambda t: t["frame"])
        last = track[-1]
        recent = [t for t in track if t["frame"] >= last["frame"] - LAND_CLICK_STILL_FRAMES]
        still = all(math.hypot(t["x"] - last["x"], t["y"] - last["y"]) < 3 for t in recent)
        clearance = dry.distance(last["x"], last["y"])
        report(still and last["over_water"] == "yes" and clearance >= COAST_CLEARANCE,
               "%s stopped on the water %d or more from dry ground (at %.0f,%.0f: over water %s, %.0f from dry ground, "
               "stopped %s)" % (name, COAST_CLEARANCE, last["x"], last["y"], last["over_water"], clearance, still))
        report(math.hypot(last["x"] - LAND_CLICK[0], last["y"] - LAND_CLICK[1]) <
               math.hypot(start[0] - LAND_CLICK[0], start[1] - LAND_CLICK[1]) - 200,
               "%s sailed towards the point on land (%.0f from it at the end)" % (
                   name, math.hypot(last["x"] - LAND_CLICK[0], last["y"] - LAND_CLICK[1])))


def one_unit(tracks, template, start):
    """The track of player1's unit of this template that the test placed at start (the computer builds its own too)."""
    placed = [t for t in tracks if t["template"] == template and t["player_name"] == "player1" and
              math.hypot(t["x"] - start[0], t["y"] - start[1]) < 20]
    if not placed:
        return []
    first = min(placed, key=lambda t: t["frame"])
    return sorted((t for t in tracks if t["id"] == first["id"]), key=lambda t: t["frame"])


def still_far(track, goal, near):
    """The first stretch of SHORE_STILL_FRAMES or more a tracked unit stood within 10 of one place, farther than near
    from goal, as text (or None)."""
    index = 0
    while index < len(track):
        end = index
        while (end + 1 < len(track) and
               math.hypot(track[end + 1]["x"] - track[index]["x"], track[end + 1]["y"] - track[index]["y"]) < 10):
            end += 1
        first, last = track[index], track[end]
        if (last["frame"] - first["frame"] >= SHORE_STILL_FRAMES and
                math.hypot(first["x"] - goal[0], first["y"] - goal[1]) > near):
            return "frames %d-%d at %.0f,%.0f" % (first["frame"], last["frame"], first["x"], first["y"])
        index = end + 1
    return None


def check_ally_capture(log):
    """The computer ally's Red Guards chose the neutral ShipyardCity2, the local player captured it while they walked:
    they never begin to capture it (using_ability=yes near it), and it stays the local player's."""
    tracks = read_tracks(log)
    _, x, y, _ = [s for s in bay.shipyards() if s[0] == "ShipyardCity2"][0]
    yards = [t for t in tracks if t["template"] == "EndTechShipyard" and math.hypot(t["x"] - x, t["y"] - y) < 5]
    guards = [t for t in tracks if t["template"] == "ChinaInfantryRedguard" and t["player_name"] == "player1"]
    taken = min((t["frame"] for t in yards if t["player_name"] == "player0"), default=None)
    report(taken is not None, "the local player's Black Lotus captured ShipyardCity2 (frame %s)" % taken)
    if taken is None:
        return

    def distance(t):
        return math.hypot(t["x"] - x, t["y"] - y)
    start = {t["id"]: distance(t) for t in guards if t["frame"] == min(g["frame"] for g in guards)}
    at_capture = {t["id"]: distance(t) for t in guards if t["frame"] == taken}
    report(len(start) == 2 and len(at_capture) == 2 and all(
        at_capture[i] < start[i] - 100 and at_capture[i] > 150 for i in start),
        "the computer ally's 2 Red Guards were walking to ShipyardCity2 when it was captured (it was their capture's "
        "target while neutral): from %s to %s away" % (sorted("%.0f" % v for v in start.values()),
                                                      sorted("%.0f" % v for v in at_capture.values())))
    began = [t for t in guards if t["frame"] >= taken and t.get("using_ability", "yes") == "yes" and distance(t) < 250]
    report(not began, "no Red Guard of the ally began to capture the local player's ShipyardCity2 (the EVA's "
           "\"our building is being captured\"): %s" % (
               ["frame %d id %s at %.0f" % (t["frame"], t["id"], distance(t)) for t in began[:4]] or "none"))
    last = max(t["frame"] for t in yards)
    report(all(t["player_name"] == "player0" for t in yards if t["frame"] == last),
           "ShipyardCity2 is still the local player's at the end")


def sail_orders():
    """(shipyard, first base number, far base number): each shipyard's ship goes first to the sea off the base nearest
    its water (out of its bay into the open sea), then to the sea off the base farthest from it."""
    orders = []
    for name, x, y, _ in bay.shipyards():
        sx, sy = bay.shipyard_spawn(name)

        def distance(number):
            px, py = bay.sea_points(number)[1]
            return math.hypot(px - sx, py - sy)
        orders.append((name, min(bay.BASES, key=distance), max(bay.BASES, key=distance)))
    return orders


def sea_route(near, target):
    """The waypoints a ship passes from the sea off base `near` to that off `target`, the shorter way round the ring
    1..6: each base's sea and the bay mouth between two (short legs over open water)."""
    forward = (target - near) % 6
    step = 1 if forward <= 3 else -1
    route = ["Sea %d" % near]
    number = near
    while number != target:
        following = (number - 1 + step) % 6 + 1
        first, second = (number, following) if step == 1 else (following, number)
        route += ["Sea %d-%d" % (first, second), "Sea %d" % following]
        number = following
    return route


def route_of(name, near, target):
    """A ship's route; a city shipyard's ship goes on to the next bay's mouth past its far base, so that no two ships
    end at the same waypoint (crowded there, one is pushed up the coast)."""
    route = sea_route(near, target)
    if name.startswith("ShipyardCity"):
        previous = int(route[-3].split()[1]) if len(route) >= 3 else near
        following = (target - 1 + (1 if (target - previous) % 6 == 1 else -1)) % 6 + 1
        first, second = sorted((target, following)) if {target, following} != {1, 6} else (6, 1)
        route.append("Sea %d-%d" % (first, second))
    return route


def waypoint_point(name):
    numbers = [int(part) for part in name.split()[1].split("-")]
    if len(numbers) == 1:
        return bay.sea_points(numbers[0])[1]
    return bay.bay_mouth(numbers[0])


def scripts(kind):
    if kind in ("sail", "sail-direct"):
        # The ships cannot be sunk (the computer player's defences shoot at what sails by its base).
        direct = kind == "sail-direct"
        actions = []
        legs = {}
        for index, (name, near, target) in enumerate(sail_orders()):
            x, y = bay.shipyard_spawn(name)
            unit = "Sail%d" % (index + 1)
            actions.append({"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                ["UNIT", unit], ["OBJECT_TYPE", "EndShipBattleship"], ["TEAM", "teamplayer0"],
                ["COORD3D", [round(x), round(y), 0]], ["ANGLE", 0.0]]})
            actions.append({"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                ["UNIT", unit], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]})
            route = route_of(name, near, target)
            if direct:
                route = route[-1:]
            for leg, waypoint in enumerate(route):
                legs.setdefault(leg, []).append({"type": "MOVE_NAMED_UNIT_TO", "params": [
                    ["UNIT", unit], ["WAYPOINT", waypoint]]})
        result = [{"name": "Setup", "comment": "Test only (run-bay-of-pigs-map-tests-macos.sh, BayOfPigsSail%s): an "
                   "indestructible battleship of the local player on each shipyard's water; %s" % (
                       "Direct" if direct else "",
                       "at 1 s each is ordered straight to its route's last waypoint (the sea off the base farthest "
                       "from it, a city shipyard's ship the bay's mouth past it), across the island." if direct else
                       "at 1 s each sails to the sea off the base nearest it (out of its bay), then every %d s on to the "
                       "next bay's mouth and base's sea round the island, to the base farthest from it (a player's "
                       "move orders over open water)." % SAIL_LEG_SECONDS),
                   "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]], "actions": actions}]
        for leg in sorted(legs):
            counter = "Leg%d" % leg
            actions.append({"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", counter],
                                                                         ["REAL", 1.0 + SAIL_LEG_SECONDS * leg]]})
            result.append({"name": counter, "oneShot": True, "conditions": [[{"type": "TIMER_EXPIRED", "params": [
                ["COUNTER", counter]]}]], "actions": legs[leg]})
        return result
    if kind == "capture":
        name, x, y, angle = [s for s in bay.shipyards() if s[0] == "ShipyardCity2"][0]
        lx, ly = x + 110 * math.cos(angle) - 90 * math.sin(angle), y + 110 * math.sin(angle) + 90 * math.cos(angle)
        return [
            {"name": "Setup", "comment": "Test only (run-bay-of-pigs-map-tests-macos.sh, BayOfPigsCapture): a Black Lotus "
             "of the local player behind the city shipyard ShipyardCity2; at 1 s it captures it (her capture needs no "
             "upgrade).", "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]], "actions": [
                {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                    ["UNIT", "Lotus"], ["OBJECT_TYPE", "ChinaInfantryBlackLotus"], ["TEAM", "teamplayer0"],
                    ["COORD3D", [round(lx), round(ly), 0]], ["ANGLE", 0.0]]},
                {"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", "Capture"], ["REAL", 1.0]]}]},
            {"name": "Capture", "oneShot": True,
             "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", "Capture"]]}]], "actions": [
                {"type": "NAMED_USE_COMMANDBUTTON_ABILITY_ON_NAMED", "params": [
                    ["UNIT", "Lotus"], ["COMMANDBUTTON_ABILITY", "Command_ChinaInfantryBlackLotusCaptureHack"],
                    ["UNIT", "ShipyardCity2"]]}]}]
    if kind == "coast-sail":
        actions = []
        moves = []
        for index, (start, end) in enumerate(COAST_ROUTES):
            unit = "Coast%d" % (index + 1)
            actions += [
                {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                    ["UNIT", unit], ["OBJECT_TYPE", "EndShipGunboat"], ["TEAM", "teamplayer0"],
                    ["COORD3D", [start[0], start[1], 0]], ["ANGLE", 0.0]]},
                {"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                    ["UNIT", unit], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]}]
            moves.append({"type": "MOVE_NAMED_UNIT_TO", "params": [["UNIT", unit], ["WAYPOINT", "Coast %d" % (index + 1)]]})
        actions.append({"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", "Sail"], ["REAL", 1.0]]})
        return [
            {"name": "Setup", "comment": "Test only (run-bay-of-pigs-map-tests-macos.sh, BayOfPigsCoastSail; the owner's "
             "playtest of 15/12/2026): %d indestructible gunboats of the local player; at 1 s each sails to its "
             "waypoint \"Coast <n>\" round a corner of the island (one move order). Before the fix they sailed along "
             "the coast on the beach." % len(COAST_ROUTES),
             "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]], "actions": actions},
            {"name": "Sail", "oneShot": True,
             "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", "Sail"]]}]], "actions": moves}]
    if kind == "ship-hunt":
        return [
            {"name": "Setup", "comment": "Test only (run-bay-of-pigs-map-tests-macos.sh, BayOfPigsShipHunt; the owner's "
             "playtest of 15/12/2026): a gunboat of the computer player1 (Hunter) at the mouth of the bay between "
             "bases 1 and 2; an indestructible Crusader of the local player inland of that bay's end (the replay's "
             "tank) and an indestructible gunboat of his (Prey) on the open sea off base 2; at 1 s the Hunter hunts. "
             "Before the fix it hunted his targets on land too and sailed to the water nearest them.",
             "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]], "actions": [
                {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                    ["UNIT", "Hunter"], ["OBJECT_TYPE", "EndShipGunboat"], ["TEAM", "teamplayer0"],
                    ["COORD3D", [HUNTER[0], HUNTER[1], 0]], ["ANGLE", 0.0]]},
                {"type": "NAMED_TRANSFER_OWNERSHIP_PLAYER", "params": [["UNIT", "Hunter"], ["SIDE", "player1"]]},
                {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                    ["UNIT", "HuntTank"], ["OBJECT_TYPE", "AmericaTankCrusader"], ["TEAM", "teamplayer0"],
                    ["COORD3D", [HUNT_TANK[0], HUNT_TANK[1], 0]], ["ANGLE", 0.0]]},
                {"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                    ["UNIT", "HuntTank"], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]},
                {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                    ["UNIT", "Prey"], ["OBJECT_TYPE", "EndShipGunboat"], ["TEAM", "teamplayer0"],
                    ["COORD3D", [HUNT_PREY[0], HUNT_PREY[1], 0]], ["ANGLE", 0.0]]},
                {"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                    ["UNIT", "Prey"], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]},
                {"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", "Hunt"], ["REAL", 1.0]]}]},
            {"name": "Hunt", "oneShot": True,
             "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", "Hunt"]]}]], "actions": [
                {"type": "NAMED_HUNT", "params": [["UNIT", "Hunter"]]}]}]
    if kind == "shore-attack":
        unit, template, start, target = SHORE_GUNBOAT
        walker, walker_template, walker_start, _ = SHORE_WALKER
        actions = [
            {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                ["UNIT", unit], ["OBJECT_TYPE", template], ["TEAM", "teamplayer0"],
                ["COORD3D", [start[0], start[1], 0]], ["ANGLE", 0.0]]},
            {"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                ["UNIT", unit], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]},
            {"type": "NAMED_TRANSFER_OWNERSHIP_PLAYER", "params": [["UNIT", unit], ["SIDE", "player1"]]},
            {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                ["UNIT", "ShoreTank"], ["OBJECT_TYPE", "AmericaTankCrusader"], ["TEAM", "teamplayer0"],
                ["COORD3D", [target[0], target[1], 0]], ["ANGLE", 0.0]]},
            {"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                ["UNIT", "ShoreTank"], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]},
            {"type": "NAMED_SET_HELD", "params": [["UNIT", "ShoreTank"], ["BOOLEAN", 1]]},
            {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                ["UNIT", walker], ["OBJECT_TYPE", walker_template], ["TEAM", "teamplayer0"],
                ["COORD3D", [walker_start[0], walker_start[1], 0]], ["ANGLE", 0.0]]},
            {"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                ["UNIT", walker], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]},
            {"type": "NAMED_TRANSFER_OWNERSHIP_PLAYER", "params": [["UNIT", walker], ["SIDE", "player1"]]},
            {"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", "Order"], ["REAL", 1.0]]}]
        return [
            {"name": "Setup", "comment": "Test only (run-bay-of-pigs-map-tests-macos.sh, BayOfPigsShoreAttack; the "
             "owner's playtest of 17/12/2026): an indestructible gunboat of the computer player1 in the creek south "
             "of base 6 and a held, indestructible tank of the local player inland of it, in the Gattling's reach "
             "only from the sea west of the island; an indestructible soldier of player1 on the shore of base 1, its "
             "goal in base 6 across the bay. At 1 s the gunboat is ordered to attack the tank and the soldier to "
             "walk to his goal. Before the fix the gunboat sailed to the end of the creek and stayed there, the "
             "soldier stood on the shore.",
             "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]], "actions": actions},
            {"name": "Order", "oneShot": True,
             "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", "Order"]]}]], "actions": [
                {"type": "NAMED_ATTACK_NAMED", "params": [["UNIT", unit], ["UNIT", "ShoreTank"]]},
                {"type": "MOVE_NAMED_UNIT_TO", "params": [["UNIT", walker], ["WAYPOINT", walker + " goal"]]}]}]
    if kind == "ally-capture":
        # The owner's playtest of 15/12/2026: his computer ally's tech capture team (a hunt with the capture ability)
        # chose a shipyard while it was neutral, he captured it while they walked, and they began to capture it
        # anyway ("our building is being captured"), giving up half a second later.
        name, x, y, angle = [s for s in bay.shipyards() if s[0] == "ShipyardCity2"][0]
        lx, ly = x + 110 * math.cos(angle) - 90 * math.sin(angle), y + 110 * math.sin(angle) + 90 * math.cos(angle)
        gx, gy = ALLY_GUARDS
        actions = [
            {"type": "PLAYER_RELATES_PLAYER", "params": [["SIDE", "player0"], ["SIDE", "player1"], ["RELATION", 2]]},
            {"type": "PLAYER_RELATES_PLAYER", "params": [["SIDE", "player1"], ["SIDE", "player0"], ["RELATION", 2]]},
            {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                ["UNIT", "Lotus"], ["OBJECT_TYPE", "ChinaInfantryBlackLotus"], ["TEAM", "teamplayer0"],
                ["COORD3D", [round(lx), round(ly), 0]], ["ANGLE", 0.0]]}]
        for index in range(2):
            unit = "AllyRedguard%d" % (index + 1)
            actions += [
                {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                    ["UNIT", unit], ["OBJECT_TYPE", "ChinaInfantryRedguard"], ["TEAM", "teamplayer0"],
                    ["COORD3D", [gx + 30 * index, gy, 0]], ["ANGLE", 0.0]]},
                {"type": "NAMED_TRANSFER_OWNERSHIP_PLAYER", "params": [["UNIT", unit], ["SIDE", "player1"]]},
                {"type": "NAMED_RECEIVE_UPGRADE", "params": [["UNIT", unit],
                                                             ["UPGRADE", "Upgrade_InfantryCaptureBuilding"]]}]
        actions += [
            {"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", "Order"], ["REAL", ALLY_ORDER_SECONDS]]},
            {"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", "Capture"], ["REAL", ALLY_CAPTURE_SECONDS]]}]
        return [
            {"name": "Setup", "comment": "Test only (run-bay-of-pigs-map-tests-macos.sh, BayOfPigsAllyCapture; the "
             "owner's playtest of 15/12/2026): the computer player1 is the local player's ally; two Red Guards of "
             "player1 on the city's land with the capture upgrade, ShipyardCity2 the shipyard nearest them; at %g s "
             "the local player's Black Lotus begins to capture ShipyardCity2; at %g s, their capture charged, the two "
             "are ordered to capture it, still neutral (as the computer's capture hunt chose it in the playtest); the "
             "Lotus takes it while they walk. Before the fix they reached it and began the capture of their ally's "
             "shipyard." % (ALLY_CAPTURE_SECONDS, ALLY_ORDER_SECONDS),
             "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]], "actions": actions},
            {"name": "Order", "oneShot": True,
             "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", "Order"]]}]], "actions": [
                {"type": "NAMED_USE_COMMANDBUTTON_ABILITY_ON_NAMED", "params": [
                    ["UNIT", "AllyRedguard%d" % (index + 1)],
                    ["COMMANDBUTTON_ABILITY", "Command_ChinaInfantryRedGuardCaptureBuilding"],
                    ["UNIT", "ShipyardCity2"]]} for index in range(2)]},
            {"name": "Capture", "oneShot": True,
             "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", "Capture"]]}]], "actions": [
                {"type": "NAMED_USE_COMMANDBUTTON_ABILITY_ON_NAMED", "params": [
                    ["UNIT", "Lotus"], ["COMMANDBUTTON_ABILITY", "Command_ChinaInfantryBlackLotusCaptureHack"],
                    ["UNIT", "ShipyardCity2"]]}]}]
    if kind == "unmanned-ship":
        def spawn(unit, template, team, point):
            return [{"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                        ["UNIT", unit], ["OBJECT_TYPE", template], ["TEAM", team],
                        ["COORD3D", [point[0], point[1], 0]], ["ANGLE", 0.0]]},
                    {"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                        ["UNIT", unit], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]}]
        wx, wy = UNMANNED_WALKERS
        actions = (spawn("UnmannedGunboat", "EndShipGunboat", "teamplayer0", UNMANNED_GUNBOAT) +
                   [{"type": "NAMED_SET_UNMANNED_STATUS", "params": [["UNIT", "UnmannedGunboat"]]}] +
                   spawn("UnmannedHumvee", "AmericaVehicleHumvee", "teamplayer0", UNMANNED_HUMVEE) +
                   spawn("Boarder", "GLAInfantryRebel", "teamplayer0", (wx, wy)) +
                   spawn("LandBoarder", "GLAInfantryRebel", "teamplayer0", UNMANNED_LAND_BOARDER) +
                   spawn("Capturer1", "GLAInfantryRebel", "teamPlyrCivilian", (wx + 30, wy)) +
                   spawn("Capturer2", "GLAInfantryRebel", "teamPlyrCivilian", (wx - 30, wy)) +
                   [{"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", "Order"], ["REAL", 1.0]]},
                    {"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", "LandOrder"], ["REAL", 20.0]]}])
        return [
            {"name": "Setup", "comment": "Test only (run-bay-of-pigs-map-tests-macos.sh, BayOfPigsUnmannedShip; the "
             "owner's playtest of 30/12/2026, his save 00000053.sav): an unmanned gunboat (the neutral player's, as "
             "after Jarmen Kell's shot) off the shore where he saw it, three indestructible rebels 360 inland of it "
             "(one of the local player's, two of the civilian player's team), a Humvee on land and a rebel of the "
             "local player next to it. At 1 s the local player's rebel is ordered into the gunboat and the civilian "
             "team to capture the nearest unowned unit (the script action of the computer's team \"Alert Capture "
             "Neutrals\"); at 20 s the Humvee is made unmanned and the other rebel ordered into it. Before the fix the "
             "three walked to the shore "
             "nearest the gunboat and ran on the spot there.",
             "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]], "actions": actions},
            {"name": "Order", "oneShot": True,
             "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", "Order"]]}]], "actions": [
                {"type": "NAMED_ENTER_NAMED", "params": [["UNIT", "Boarder"], ["UNIT", "UnmannedGunboat"]]},
                {"type": "TEAM_CAPTURE_NEAREST_UNOWNED_FACTION_UNIT", "params": [["TEAM", "teamPlyrCivilian"]]}]},
            {"name": "LandOrder", "oneShot": True,
             "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", "LandOrder"]]}]], "actions": [
                {"type": "NAMED_SET_UNMANNED_STATUS", "params": [["UNIT", "UnmannedHumvee"]]},
                {"type": "NAMED_ENTER_NAMED", "params": [["UNIT", "LandBoarder"], ["UNIT", "UnmannedHumvee"]]}]}]
    if kind == "fleet-waves":
        setup = [
            {"type": "NAMED_TRANSFER_OWNERSHIP_PLAYER", "params": [["UNIT", FLEET_SHIPYARD], ["SIDE", "player1"]]},
            {"type": "PLAYER_GIVE_MONEY", "params": [["SIDE", "player1"], ["INT", 20000]]},
            {"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", "FleetKeeper"], ["REAL", 1.0]]}]
        for name, _, second in FLEET_PREYS:
            setup.append({"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", name], ["REAL", float(second)]]})
        result = [
            {"name": "Setup", "comment": "Test only (run-bay-of-pigs-map-tests-macos.sh, BayOfPigsFleetWaves; the "
             "owner's playtest of 30/12/2026): the computer player1 owns the shipyard of its base from the start, with "
             "money for its ships; unarmed transports of the local player come on the open sea one after another, far "
             "apart. "
             "Before the fix its ships hunted once, when built, and then stayed where that hunt ended.",
             "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]], "actions": setup},
            {"name": "FleetKeeper", "comment": "At 1 s the local player's Command Center and dozer go (the computer's "
             "battleship reached them from the sea and kept the hunt going); his indestructible Power Plant on the "
             "plateau top keeps him in the game.",
             "oneShot": True, "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", "FleetKeeper"]]}]],
             "actions": [
                {"type": "TEAM_DELETE", "params": [["TEAM", "teamplayer0"]]},
                {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                    ["UNIT", "FleetKeeper"], ["OBJECT_TYPE", "AmericaPowerPlant"], ["TEAM", "teamplayer0"],
                    ["COORD3D", [FLEET_KEEPER[0], FLEET_KEEPER[1], 0]], ["ANGLE", 0.0]]},
                {"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                    ["UNIT", "FleetKeeper"], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]}]}]
        for name, (x, y), _ in FLEET_PREYS:
            result.append({"name": name, "oneShot": True,
                           "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", name]]}]], "actions": [
                {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                    ["UNIT", name], ["OBJECT_TYPE", FLEET_PREY], ["TEAM", "teamplayer0"],
                    ["COORD3D", [x, y, 0]], ["ANGLE", 0.0]]}]})
        return result
    if kind == "land-click":
        actions = []
        for name, template, start in LAND_CLICK_SHIPS:
            actions += [
                {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION", "params": [
                    ["UNIT", name], ["OBJECT_TYPE", template], ["TEAM", "teamplayer0"],
                    ["COORD3D", [start[0], start[1], 0]], ["ANGLE", 0.0]]},
                {"type": "UNIT_AFFECT_OBJECT_PANEL_FLAGS", "params": [
                    ["UNIT", name], ["OBJECT_PANEL_FLAG", "Indestructible"], ["BOOLEAN", 1]]}]
        return [
            {"name": "Setup", "comment": "Test only (run-bay-of-pigs-map-tests-macos.sh, BayOfPigsLandClick; the boat "
             "audit after the owner's playtest of 30/12/2026): an indestructible battleship and gunboat of the local "
             "player on the sea off base 2; the run selects them and orders them to a point on land inland of the bay "
             "between bases 1 and 2 (-testMapSelect, -testMapMove: a right click there). Before the fix the battleship "
             "stopped at the bay's end with its centre on the beach.",
             "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]], "actions": actions}]
    raise SystemExit("no such test copy: %s" % kind)


def main(argv):
    if len(argv) == 3 and argv[1] == "points":
        with open(argv[2], "w") as out:
            out.write(points())
        return 0
    if len(argv) == 4 and argv[1] == "scripts":
        with open(argv[3], "w") as out:
            json.dump(scripts(argv[2]), out, indent=1)
        waypoints = test_waypoints(argv[2])
        if waypoints:
            with open(os.path.splitext(argv[3])[0] + ".waypoints.json", "w") as out:
                json.dump(waypoints, out, indent=1)
        return 0
    if len(argv) == 2 and argv[1] == "load-objects":
        print(load_objects())
        return 0
    if len(argv) == 3 and argv[1] == "coast-points":
        with open(argv[2], "w") as out:
            out.write(coast_points())
        return 0
    checks = {"load": check_load, "coast": check_coast, "sail": check_sail,
              "sail-direct": lambda log: check_sail(log, direct=True), "capture": check_capture, "six": check_six,
              "ally-capture": check_ally_capture, "coast-sail": check_coast_sail, "ship-hunt": check_ship_hunt,
              "shore-attack": check_shore_attack, "unmanned-ship": check_unmanned_ship,
              "land-click": check_land_click, "fleet-waves": check_fleet_waves}
    if len(argv) != 3 or argv[1] not in checks:
        sys.stderr.write(__doc__)
        return 100
    checks[argv[1]](argv[2])
    return failures


if __name__ == "__main__":
    sys.exit(main(sys.argv))
