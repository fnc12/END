#!/usr/bin/env python3
"""Build the tech shipyard's test map through the END Editor's agent server, the commands an agent uses.

    build_test_map.py <end-editor-cli> <Zero Hour data> <Generals data> <work folder>

END-SHIPYARD-DESIGN.md. Starts `end-editor-cli --serve` on a free port with a throwaway store and makes, with commands
only (Editor/README.md, "Agent server"):

  1. map.new "ShipyardTest": 2000 x 1200 units of land at height 30, two start positions (west 200,600, east
     1800,600); a strait between them: the ground lowered to 8 from x 620 to 1380 (with a slope), the water area
     "Strait" at 22 over it. Nobody can walk across.
  2. The map is opened again as an EA map with this folder's map.ini and map.str next to it (an agent cannot write a
     whole map.ini through the server yet), so the editor knows the map's own objects, and gets four EndTechShipyard,
     two on each shore, each turned so that its sea side faces the strait, named ShipyardW1, ShipyardW2 (west, south
     to north) and ShipyardE1, ShipyardE2 (east) with the objectName property, all the neutral player's; and the
     waypoints "RallyEast" in the strait near the east shore and "ShipyardView" near W1 (a camera's point).
  3. map.save to <work>/ShipyardTest.endmap (the map.ini and map.str inside), and the EA map of it written as
     <work>/ShipyardTest.map with map.ini and map.str next to it (run-shipyard-tests-macos.sh adds the EA scripts of
     each run to it).

Nothing of the game is written into the repository; the map is made from the player's own game data.
Exit code 0 when both are written.
"""
import json
import os
import shutil
import socket
import sqlite3
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
NAME = "ShipyardTest"

# The shipyards: name, x, y, angle. The sea is on the shipyard's -x side (map.ini): angle pi on the west shore turns
# it to the east, angle 0 on the east shore keeps it to the west. Each hangar stands 112 units from the water's edge
# (the shore of look A in END-SHIPYARD-DESIGN.md), the water's edge at x 600 and 1400.
SHIPYARDS = [
    ("ShipyardW1", 488, 350, 3.14159265),
    ("ShipyardW2", 488, 850, 3.14159265),
    ("ShipyardE1", 1512, 350, 0.0),
    ("ShipyardE2", 1512, 850, 0.0),
]
RALLY_EAST = (1250, 600)
SUPPLIES = [(330, 760), (1670, 440)]
AI_AREAS = [
    ("InnerPerimeter1", "60,300;420,300;420,900;60,900"),
    ("OuterPerimeter1", "20,40;590,40;590,1160;20,1160"),
    ("InnerPerimeter2", "1580,300;1940,300;1940,900;1580,900"),
    ("OuterPerimeter2", "1410,40;1980,40;1980,1160;1410,1160"),
]
# A point for a camera (a script's MOVE_CAMERA_TO, for screenshots): the west shipyard W1 from the strait.
SHIPYARD_VIEW = (700, 420)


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
        print("%d %s %s" % (status, parts[0], data.get("note", data.get("error", ""))))
        if status != 200 or not data.get("ok", False):
            raise SystemExit("refused: %s" % "\t".join(parts))
        return data


def write_ea_map(end_map, folder):
    """The EA .map inside an END map (its map_chunks row), with this folder's map.ini and map.str next to it."""
    os.makedirs(folder, exist_ok=True)
    connection = sqlite3.connect("file:%s?mode=ro" % end_map, uri=True)
    try:
        (data,) = connection.execute("select bytes from map_chunks where id = 1").fetchone()
    finally:
        connection.close()
    target = os.path.join(folder, NAME + ".map")
    with open(target, "wb") as out:
        out.write(data)
    shutil.copyfile(os.path.join(HERE, "map.ini"), os.path.join(folder, "map.ini"))
    # This folder's strings and the map's name in the game's list (map.new's label, MAP:ShipyardTest).
    with open(os.path.join(HERE, "map.str"), encoding="utf-8") as source:
        strings = source.read()
    with open(os.path.join(folder, "map.str"), "w", encoding="utf-8") as out:
        out.write(strings + "MAP:%s\n\"Shipyard Test\"\nEND\n" % NAME)
    return target


def neutral_team(agent):
    for player in agent.get("/map/players")["players"]:
        if player["neutral"]:
            return player["team"]
    raise SystemExit("the map has no neutral player")


def main(argv):
    if len(argv) != 5:
        sys.stderr.write(__doc__)
        return 2
    cli, zh_data, generals_data, work = argv[1], argv[2], argv[3], os.path.abspath(argv[4])
    os.makedirs(work, exist_ok=True)
    user_maps = os.path.join(work, "editor-maps")
    os.makedirs(user_maps, exist_ok=True)
    port = free_port()
    store = tempfile.mkdtemp(prefix="shipyard-store-")
    server = subprocess.Popen([cli, zh_data, "--base", generals_data, "--db", os.path.join(store, "store.sqlite"),
                               "--serve", str(port)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        agent = AgentServer("http://127.0.0.1:%d" % port)
        for _ in range(600):
            try:
                agent.get("/wait?until=work&timeout=600000")
                break
            except (urllib.error.URLError, ConnectionError):
                time.sleep(0.2)
        agent.command("maps.user", user_maps)
        texture = agent.get("/new_map")["new_map"]["texture"]
        # 1. The land and the strait.
        agent.command("map.new", NAME, "200", "120", "20", "30", texture, "2", "replace")
        agent.command("map.start", "1", "200,600")
        agent.command("map.start", "2", "1800,600")
        agent.command("terrain.height", "rect:620,0,1380,1200", "set", "8", "20")
        # A beach on each shore between its two shipyards, a ramp from the sea bed up to the land, where an amphibious
        # transport drives out of the water and back (the rest of the shore is a cliff).
        agent.command("terrain.ramp", "700,600,8", "520,600,30", "140")
        agent.command("terrain.ramp", "1300,600,8", "1480,600,30", "140")
        agent.command("water.area", "Strait", "22", "rect:560,0,1440,1200")
        # The skirmish AI's base areas (the polygon triggers InnerPerimeter<n> and OuterPerimeter<n> of start
        # position n that its scripts read as [Skirmish]MyInnerPerimeter / MyOuterPerimeter, ScriptEngine): each
        # shore's land, the outer one up to the water's edge. Map layout, not rules.
        for name, points in AI_AREAS:
            agent.command("polygon.create", name, points)
        first = os.path.join(user_maps, NAME, NAME + ".endmap")
        agent.command("map.save", first)
        # 2. Again as an EA map with the map's own objects next to it.
        draft = write_ea_map(first, os.path.join(work, "draft"))
        agent.command("map.open", draft)
        team = neutral_team(agent)
        for name, x, y, angle in SHIPYARDS:
            placed = agent.command("map.place", "EndTechShipyard", str(x), str(y), str(angle), team)
            agent.command("selection.set", str(placed["object"]))
            agent.command("selection.property", "objectName", "string", name)
        # A supply source near each start, so a computer player builds its whole base (War Factory, Arms Dealer)
        # and its ship teams (map layout: placeholders).
        for x, y in SUPPLIES:
            agent.command("map.place", "SupplyWarehouse", str(x), str(y), "0", team)
        agent.command("placement.waypoint")
        for name, (x, y) in (("RallyEast", RALLY_EAST), ("ShipyardView", SHIPYARD_VIEW)):
            agent.command("map.click_right", str(x), str(y), "")
            agent.command("selection.property", "waypointName", "string", name)
            agent.command("selection.set", "")
        agent.command("placement.cancel")
        rally = [row["id"] for row in agent.get("/map/objects")["objects"] if row["kind"] == "waypoint"]
        agent.command("selection.set", "")
        placed = agent.get("/map/objects?template=EndTechShipyard")["objects"]
        if len(placed) != len(SHIPYARDS):
            raise SystemExit("shipyards on the map: %d" % len(placed))
        print("shipyards %s, waypoints %s" % ([(row["id"], row["x"], row["y"]) for row in placed], rally))
        # 3. Saved.
        end_map = os.path.join(work, NAME + ".endmap")
        agent.command("map.save", end_map)
        write_ea_map(end_map, work)
        print("saved %s and %s" % (end_map, os.path.join(work, NAME + ".map")))
    finally:
        server.terminate()
        server.wait()
        shutil.rmtree(store, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
