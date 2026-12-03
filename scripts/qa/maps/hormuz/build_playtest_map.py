#!/usr/bin/env python3
"""Build the Hormuz playtest map through the END Editor's agent server, the commands an agent uses.

    build_playtest_map.py <end-editor-cli> <Zero Hour data> <Generals data> <out.endmap> [<map name>]

Starts `end-editor-cli --serve` on a free port with a throwaway store, then sends only commands
(Editor/README.md, "Agent server"): map.open of the stock Tournament B, the map's name in the map list
(WorldInfo's mapName, the label MAP:HormuzPlaytest3 by default, and its string), the strings of
map.str next to this file, one polygon.create per area of setup.json (the same areas the test map
HormuzTest has), the tech oil derricks given to the neutral player (selection.set of every
TechOilDerrick, selection.owner of the neutral team: the stock map puts them on the civilian player's
team, and AutoDepositUpdate pays an uncaptured derrick's income to whoever owns it unless that is the
neutral player; END-TRIGGERS-DESIGN.md 13.3), the whole trigger set of hormuz.etg in one
triggers.set_all_text (its comments outside the triggers left out: the map file keeps comments only
inside a trigger), and map.save to <out.endmap>. Nothing of the game is written into the repository; the
map is made from the player's own game data. The map's name defaults to "Hormuz Playtest 3"
(END-TRIGGERS-DESIGN.md 13.3). Exit code 0 when saved.
"""
import json
import os
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))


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
            raise SystemExit("refused: %s" % parts[0])
        return data


def trigger_text():
    # The set as written, without the comment lines outside the triggers (top level, column 0).
    with open(os.path.join(HERE, "hormuz.etg"), encoding="utf-8") as source:
        lines = source.read().split("\n")
    return "\n".join(line for line in lines if not line.startswith("//"))


def map_strings():
    # map.str: LABEL, "text", END blocks.
    with open(os.path.join(HERE, "map.str"), encoding="utf-8") as source:
        lines = [line.strip() for line in source.read().split("\n")]
    strings = []
    for index, line in enumerate(lines):
        if line.startswith("MAP:"):
            strings.append((line, lines[index + 1].strip('"')))
    return strings


def neutral_team(agent):
    # The neutral player's default team (the SidesList's player with an empty name: "team").
    for player in agent.get("/map/players")["players"]:
        if player["neutral"]:
            return player["team"]
    raise SystemExit("the map has no neutral player")


def main(argv):
    if len(argv) < 5:
        sys.stderr.write(__doc__)
        return 2
    cli, zh_data, generals_data, out = argv[1], argv[2], argv[3], os.path.abspath(argv[4])
    map_name = argv[5] if len(argv) > 5 else "Hormuz Playtest 3"
    label = "MAP:" + "".join(map_name.split())
    with open(os.path.join(HERE, "setup.json"), encoding="utf-8") as setup:
        areas = json.load(setup)["areas"]
    port = free_port()
    work = tempfile.mkdtemp(prefix="hormuz-playtest-")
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
        agent.command("map.open", "maps/tournamentb/tournamentb.map")
        agent.command("map.world_info.set", "mapName", "string", label)
        agent.command("map.str.set", label, map_name)
        for string_label, text in map_strings():
            agent.command("map.str.set", string_label, text)
        for area in areas:
            agent.command("polygon.create", area["name"], ";".join("%d,%d" % (x, y) for x, y in area["points"]))
        # The derricks to the neutral player, the engine's owner of a tech building nobody holds (a dying
        # player's tech buildings go back to it, Team::killTeam; TechBuildingBehavior::onDie). Capture
        # works the same (ActionManager::canCaptureBuilding: CAPTURABLE and not allied).
        derricks = [str(row["id"]) for row in agent.get("/map/objects?template=TechOilDerrick")["objects"]]
        if not derricks:
            raise SystemExit("no TechOilDerrick on the map")
        agent.command("selection.set", ",".join(derricks))
        agent.command("selection.owner", neutral_team(agent))
        agent.command("selection.set", "")
        owners = {row["owner"] for row in agent.get("/map/objects?template=TechOilDerrick")["objects"]}
        if owners != {neutral_team(agent)}:
            raise SystemExit("the derricks' owners: %s" % sorted(owners))
        agent.command("triggers.set_all_text", trigger_text())
        errors = agent.get("/map/triggers")["errors"]
        if errors:
            raise SystemExit("trigger errors: %s" % errors)
        os.makedirs(os.path.dirname(out), exist_ok=True)
        agent.command("map.save", out)
        print("saved %s" % out)
    finally:
        server.terminate()
        server.wait()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
