#!/usr/bin/env python3
"""Check that every start's base area of a built Hormuz map is still buildable (09/12/2026, the map's dressing).

    check_base_areas.py <end-editor-cli> <Zero Hour data> <Generals data> <map.endmap>

Opens the map with `end-editor-cli --serve` (read only, a throwaway store) and checks each skirmish AI base area
(the polygon triggers InnerPerimeter1..4, the area the computer builds its base in):
- no object that stops a building being placed stands in it: the game's rule (BuildAssistant::isLocationLegalToBuild,
  isRemovableForConstruction) is that an IMMOBILE object blocks a building unless it is SHRUBBERY or CLEARED_BY_BUILD
  (those are removed when the building goes up); the map's own gameplay objects (supply docks) are not decoration;
- no object that blocks a path (a STRUCTURE, or anything with a fence footprint) was added as decoration in it;
- a building fits: a 60 x 60 footprint (a War Factory's size) is legal where the ground under it varies by at most
  AllowedHeightVariationForBuilding (GameData.ini: 10), no cell is a cliff or under water and no texture forbids
  construction. Every footprint whose centre is within CORE of the start is legal, and at least MIN_SHARE of all
  footprints in the area are.
Prints the counts of the map's objects by editor group as well (for comparisons with EA's maps). Exit code: the number
of failed checks.
"""
import collections
import json
import math
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

FOOTPRINT = 60  # world units, a War Factory's size
STRIDE = 20
ALLOWED_HEIGHT_VARIATION = 10.0  # GameData.ini AllowedHeightVariationForBuilding
CORE = 450  # the start position's surroundings, where the base's first buildings go
MIN_SHARE = 0.85
# The map's gameplay objects that stand in a base area on purpose (not decoration).
GAMEPLAY = {"SupplyDock", "SupplyWarehouse", "TechOilDerrick", "EndTechShipyard"}


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class Agent:
    def __init__(self, address):
        self.address = address

    def get(self, path):
        with urllib.request.urlopen(self.address + path) as answer:
            return json.load(answer)

    def command(self, *parts):
        body = "\t".join(parts).encode("utf-8")
        request = urllib.request.Request(self.address + "/command?timeout=600000", data=body, method="POST")
        with urllib.request.urlopen(request) as answer:
            data = json.load(answer)
        if not data.get("ok"):
            raise SystemExit("refused: %s %s" % (parts[0], data))
        return data


def inside(polygon, x, y):
    result = False
    for (x0, y0), (x1, y1) in zip(polygon, polygon[1:] + polygon[:1]):
        if (y0 > y) != (y1 > y) and x < x0 + (y - y0) * (x1 - x0) / (y1 - y0):
            result = not result
    return result


def check(agent):
    failed = 0
    templates = {row["name"]: row for row in agent.get("/templates")["templates"]}
    objects = agent.get("/map/objects")["objects"]
    groups = collections.Counter()
    for row in objects:
        groups[templates.get(row["template"], {}).get("editor_sorting") or row["kind"]] += 1
    print("objects: %d %s" % (len(objects), dict(groups.most_common())))
    starts = {row["start"]: (row["x"], row["y"]) for row in objects if row.get("start")}
    polygons = {row["name"]: [(p[0], p[1]) for p in row["points"]] for row in agent.get("/map/polygons")["polygon_triggers"]}
    for number in sorted(starts):
        name = "InnerPerimeter%d" % number
        area = polygons.get(name)
        if not area:
            print("FAIL  %s: no such area" % name)
            failed += 1
            continue
        sx, sy = starts[number]
        blocking = []
        for row in objects:
            if row["kind"] in ("waypoint", "road", "bridge", "marker") or not inside(area, row["x"], row["y"]):
                continue
            kinds = set(templates.get(row["template"], {}).get("kind_of", "").split())
            if row["template"] in GAMEPLAY or "IMMOBILE" not in kinds:
                continue
            if "SHRUBBERY" in kinds or "CLEARED_BY_BUILD" in kinds or "INERT" in kinds:
                continue
            blocking.append("%s@%d,%d" % (row["template"], row["x"], row["y"]))
        print("%s  %s: no object that blocks a building in it %s" % ("PASS" if not blocking else "FAIL", name,
                                                                     blocking[:8]))
        failed += bool(blocking)
        # The terrain under every footprint of the area's bounding box that lies wholly in the area.
        x0 = math.floor(min(x for x, _ in area) / 10) * 10
        y0 = math.floor(min(y for _, y in area) / 10) * 10
        x1 = math.ceil(max(x for x, _ in area) / 10) * 10
        y1 = math.ceil(max(y for _, y in area) / 10) * 10
        snapshot = agent.get("/map/snapshot?layers=heights,passability,textures&grid=1&region=%d,%d,%d,%d"
                             % (x0, y0, x1, y1))["snapshot"]
        heights = snapshot["heights"]
        columns, rows = heights["columns"], heights["rows"]
        ox, oy = heights["origin"]
        lowest, highest = heights["lowest"], heights["highest"]
        passability = snapshot["passability"]["rows"]
        restricted = {row["key"] for row in snapshot["textures"]["legend"] if row["restrict_construction"]}
        textures = snapshot["textures"]["rows"]
        cells = FOOTPRINT // 10
        legal = total = core_total = core_legal = 0
        worst = 0.0
        for row in range(0, rows - cells + 1, STRIDE // 10):
            for column in range(0, columns - cells + 1, STRIDE // 10):
                cx = ox + (column + cells / 2) * 10
                cy = oy + (row + cells / 2) * 10
                half = FOOTPRINT / 2
                if not all(inside(area, cx + dx, cy + dy) for dx in (-half, half) for dy in (-half, half)):
                    continue
                low, high, ok = 1e9, -1e9, True
                for r in range(row, row + cells):
                    for c in range(column, column + cells):
                        low = min(low, lowest[r * columns + c])
                        high = max(high, highest[r * columns + c])
                        if passability[r][c] != "." or textures[r][c] in restricted:
                            ok = False
                ok = ok and high - low <= ALLOWED_HEIGHT_VARIATION
                total += 1
                legal += ok
                if math.hypot(cx - sx, cy - sy) <= CORE:
                    core_total += 1
                    core_legal += ok
                    worst = max(worst, high - low)
        share = legal / total if total else 0.0
        core_ok = core_total > 0 and core_legal == core_total
        print("%s  %s: every footprint within %d of the start is buildable (%d of %d; the most the ground varies "
              "under one: %.2f)" % ("PASS" if core_ok else "FAIL", name, CORE, core_legal, core_total, worst))
        failed += not core_ok
        print("%s  %s: %.1f%% of its footprints are buildable (at least %d%%)" % (
            "PASS" if share >= MIN_SHARE else "FAIL", name, 100 * share, 100 * MIN_SHARE))
        failed += share < MIN_SHARE
    return failed


def main(argv):
    if len(argv) != 5:
        sys.stderr.write(__doc__)
        return 100
    cli, zh_data, generals_data, map_path = argv[1:]
    work = tempfile.mkdtemp(prefix="hormuz-base-check-")
    port = free_port()
    server = subprocess.Popen([cli, zh_data, "--base", generals_data, "--db", os.path.join(work, "store.sqlite"),
                               "--serve", str(port)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        agent = Agent("http://127.0.0.1:%d" % port)
        for _ in range(600):
            try:
                agent.get("/wait?until=work&timeout=600000")
                break
            except (urllib.error.URLError, ConnectionError):
                time.sleep(0.2)
        agent.command("map.open", os.path.abspath(map_path))
        agent.get("/wait?until=work&timeout=600000")
        failed = check(agent)
    finally:
        server.terminate()
        server.wait()
        shutil.rmtree(work, ignore_errors=True)
    print("-- %d failed" % failed)
    return failed


if __name__ == "__main__":
    sys.exit(main(sys.argv))
