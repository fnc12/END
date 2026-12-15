#!/usr/bin/env python3
"""Check that the beaches of a built Hormuz map look like beaches (the owner's playtest of 15/12/2026).

    check_beaches.py <end-editor-cli> <Zero Hour data> <Generals data> <map.endmap>

Until 15/12/2026 each beach (a ramp next to every shipyard, two on Kharg) was a straight ramp with sheer sides and a
rectangle of light sand: on screen a light rectangle with hard edges going into the water, the coast line in steps.
Opens the map with `end-editor-cli --serve` (read only, a throwaway store) and checks every beach:
- no sheer side: along the ramp's two edges (a band SIDE_BAND wide each side of them, over the ramp's whole length),
  no cell's ground varies by more than MAX_STEP (the old ramp's sides: up to 14; the coast's own cliff lies outside
  the band);
- the light sand is no rectangle: the inland corners of the old painted rectangle are not beach sand, the beach's
  middle is.
Exit code: the number of failed checks.
"""
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_hormuz_map as hormuz  # noqa: E402
from check_base_areas import Agent, free_port  # noqa: E402

SIDE_BAND = 20  # world units on each side of a ramp's edge
MAX_STEP = 5.0  # world units of height within one cell
SAND = "SandMediumType13b"


def beaches():
    """(name, low, high, edge, direction, depth): each beach's ramp ends, the coast line's y there, the inland direction
    and how far inland the old rectangle of sand reached from there (160 on the shores, 110 on Kharg)."""
    result = []
    for name, _, shore in hormuz.SHIPYARDS:
        x = hormuz.BEACH_X[name]
        edge = hormuz.along(hormuz.NORTH_COAST if shore == "north" else hormuz.SOUTH_COAST, x)
        low, high = hormuz.beach(x, shore)
        result.append(("beach " + name, low, high, edge, 1 if shore == "north" else -1, 160))
    kx, ky = hormuz.KHARG
    for (low, high), (edge, direction) in zip(hormuz.kharg_beaches(), ((ky + 200, -1), (ky - 200, 1))):
        result.append(("Kharg beach %s" % ("north" if direction < 0 else "south"), low, high, edge, direction, 110))
    return result


def check(agent):
    failed = 0
    half = hormuz.BEACH_WIDTH / 2
    for name, low, high, edge, direction, depth in beaches():
        x = low[0]
        y0, y1 = sorted((low[1], high[1]))
        worst = 0.0
        where = None
        for side in (-1, 1):
            region = (x + side * half - SIDE_BAND, y0, x + side * half + SIDE_BAND, y1)
            snapshot = agent.get("/map/snapshot?layers=heights&grid=1&region=%d,%d,%d,%d" % region)["snapshot"]
            heights = snapshot["heights"]
            for lowest, highest in zip(heights["lowest"], heights["highest"]):
                if highest - lowest > worst:
                    worst = highest - lowest
                    where = side
        sheer = worst > MAX_STEP
        print("%s  %s: no sheer side (the most a cell's ground varies along the ramp's edges: %.3f, %s side)"
              % ("FAIL" if sheer else "PASS", name, worst, "west" if where == -1 else "east"))
        failed += sheer
        corners = [(x + side * (half + 5), edge + direction * (depth - 5)) for side in (-1, 1)]
        corner_textures = [agent.get("/map/terrain/at?x=%d&y=%d" % corner)["point"]["texture_class"]
                           for corner in corners]
        middle = agent.get("/map/terrain/at?x=%d&y=%d" % (x, edge + direction * 60))["point"]["texture_class"]
        rectangle = SAND in corner_textures or middle != SAND
        print("%s  %s: the sand is no rectangle (its middle %s, the old rectangle's inland corners %s)"
              % ("FAIL" if rectangle else "PASS", name, middle, corner_textures))
        failed += rectangle
    return failed


def main(argv):
    if len(argv) != 5:
        sys.stderr.write(__doc__)
        return 100
    cli, zh_data, generals_data, map_path = argv[1:]
    work = tempfile.mkdtemp(prefix="hormuz-beach-check-")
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
