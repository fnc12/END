#!/usr/bin/env python3
"""The LAN map of the map-controller test (run-lan-map-controller-test-linux.sh): "MapControllerLan", 3 start positions,
made by `end-editor-cli --serve` with agent commands only, then given slot rules (map_slots, the END map format's
version 3) with Python's sqlite3, as scripts/qa/maps/run-map-controller-test-macos.sh does:
  slot 1 and 2  humans (the host and the joiner) at start positions 1 and 2, team 1, their faction's starting objects;
  slot 3        a computer the map drives at start position 3, team 2, no starting objects; start position 3 owns a
                War Factory at its base and a Crusader in the middle of the map, 80 from a Battlemaster of start
                position 1 (the host's), so that the two fight by themselves.

    build_map_controller_lan_map.py <end-editor-cli> <Zero Hour data> <Generals data> <maps folder>

The map is written to <maps folder>/MapControllerLan/MapControllerLan.endmap. Prints the count of objects the computer
starts with ("computer_objects=<n>").
"""

import json
import math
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

MAP_NAME = "MapControllerLan"


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class AgentServer:
    def __init__(self, address):
        self.address = address

    def get(self, path):
        with urllib.request.urlopen(self.address + path) as answer:
            return json.load(answer)

    def command(self, *parts):
        body = "\t".join(parts).encode("utf-8")
        request = urllib.request.Request(self.address + "/command?timeout=600000", data=body, method="POST")
        try:
            with urllib.request.urlopen(request) as answer:
                data = json.load(answer)
                status = answer.status
        except urllib.error.HTTPError as error:
            data = json.load(error)
            status = error.code
        print("%d %s %s" % (status, parts[0], data.get("note", data.get("error", ""))[:160]))
        if status != 200 or not data.get("ok", False):
            raise SystemExit("refused: %s" % "\t".join(parts))
        return data


def add_slot_rules(path):
    # The tables and columns the END map writer makes for format version 3 (the reader compares them with its own,
    # column by column), the version in the header and map_info.
    connection = sqlite3.connect(path)
    connection.executescript("""
CREATE TABLE "map_slots" ("position" INTEGER PRIMARY KEY NOT NULL, "controller" TEXT NOT NULL,
    "controller_locked" INTEGER NOT NULL, "factions" TEXT NOT NULL, "faction_hidden" INTEGER NOT NULL,
    "difficulty" TEXT NOT NULL, "difficulty_locked" INTEGER NOT NULL, "start_positions" TEXT NOT NULL,
    "teams" TEXT NOT NULL, "starting_objects" TEXT NOT NULL);
CREATE TABLE "map_rules" ("key" TEXT PRIMARY KEY NOT NULL, "value" TEXT NOT NULL);
""")
    rows = [
        (0, "human", 1, "", 0, "", 0, "1;2", "1", "faction"),
        (1, "human", 1, "", 0, "", 0, "1;2", "1", "faction"),
        (2, "map", 1, "FactionAmerica;FactionChina;FactionGLA", 0, "hard", 0, "3", "2", "none"),
    ]
    connection.executemany("INSERT INTO map_slots VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)", rows)
    columns = [row[1] for row in connection.execute("PRAGMA table_info(map_info)")]
    if "minimum_end_version" not in columns:
        connection.execute("ALTER TABLE map_info ADD COLUMN \"minimum_end_version\" TEXT NOT NULL DEFAULT ''")
    connection.execute("UPDATE map_info SET format_version = 3, minimum_end_version = ?", ("0.1.7",))
    connection.commit()
    connection.execute("PRAGMA user_version = 3")
    connection.execute("VACUUM")
    connection.close()


def main():
    if len(sys.argv) != 5:
        raise SystemExit(__doc__)
    cli, zh_data, generals_data, maps = sys.argv[1:]
    work = tempfile.mkdtemp()
    port = free_port()
    server = subprocess.Popen([cli, zh_data, "--base", generals_data, "--db", os.path.join(work, "store.sqlite"),
                               "--serve", str(port)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        agent = AgentServer("http://127.0.0.1:%d" % port)
        for _ in range(240):
            try:
                agent.get("/state")
                break
            except (urllib.error.URLError, ConnectionError):
                time.sleep(0.5)
        user_maps = os.path.join(work, "Maps")
        os.makedirs(user_maps)
        agent.command("maps.user", user_maps)
        texture = agent.get("/new_map")["new_map"]["texture"]
        agent.command("map.new", MAP_NAME, "240", "200", "30", "10", texture, "3")
        starts = {o["start"]: (o["x"], o["y"]) for o in agent.get("/map/objects")["objects"] if o["start"] in (1, 2, 3)}
        (x1, y1), (x3, y3) = starts[1], starts[3]
        middle_x = (x1 + x3) / 2
        middle_y = (y1 + y3) / 2
        if min(math.hypot(x - middle_x, y - middle_y) for x, y in starts.values()) < 500:
            raise SystemExit("the fight is too near a base")
        placed = [
            ("AmericaWarFactory", x3 - 80, y3, "teamStart3"),
            ("AmericaTankCrusader", middle_x - 40, middle_y, "teamStart3"),
            ("ChinaTankBattleMaster", middle_x + 40, middle_y, "teamStart1"),
        ]
        for template, x, y, owner in placed:
            agent.command("map.place", template, "%.1f" % x, "%.1f" % y, "0", owner)
        agent.command("map.save_as", MAP_NAME, "replace")
    finally:
        server.terminate()
        server.wait()
    source = os.path.join(user_maps, MAP_NAME, MAP_NAME + ".endmap")
    target = os.path.join(maps, MAP_NAME, MAP_NAME + ".endmap")
    os.makedirs(os.path.dirname(target), exist_ok=True)
    shutil.copyfile(source, target)
    add_slot_rules(target)
    shutil.rmtree(work, ignore_errors=True)
    print("computer_objects=%d" % sum(1 for item in placed if item[3] == "teamStart3"))


if __name__ == "__main__":
    main()
