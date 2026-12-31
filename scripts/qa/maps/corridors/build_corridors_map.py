#!/usr/bin/env python3
"""Build the map "Corridors" (END-CORRIDORS-PLAN-ru.md, the map of C14) from nothing, through the END Editor's agent
server only.

    build_corridors_map.py <end-editor-cli> <Zero Hour data> <Generals data> <user Maps folder>
        [--copy <user Maps folder> <probe.etg or -> <probe.ini or -> [--waypoints <Name=x,y;Name=x,y...>]
         [--objects <Template,x,y,start,Name;...>] [--ea-path-orders]]...

Starts `end-editor-cli --serve` on a free port with a throwaway store and sends only agent commands (Editor/README.md,
"Agent server"), the way an AI connected to the editor builds a map, and saves it as
<user Maps folder>/Corridors/Corridors.endmap (the game's list shows "Corridors (2)"). Nothing of the game is written
into the repository: the map is made from the player's own game data. With --copy, after the map a test copy of it is
saved in the same editor session under the same name in another user Maps folder: the map opened again, the probe's
triggers added after the map's (corridors.etg) and the probe's INI after the map's (map.ini), and with --waypoints
the probe's own waypoints (unlinked, at those points), with --objects the probe's own named objects (owned by the
start position, facing east), and with --ea-path-orders the map's trigger "Waves go on
ahead" turned off at the start (EA's way back to the waypoint after a fight), for run-corridors-map-tests-macos.sh.
Exit code 0 when saved.

Everything the map holds is the map file's own (the owner's rule: a map carries its content):
- the slot rules (the editor's map.slots.* and map.rules.set): slot 1 the human, locked, his faction America hidden
  (he plays Colonel Burton only), no start position, team 1 or 2, no starting objects; slots 2 and 3 computer players
  the map's triggers drive (controller map), locked, America, China or the GLA, difficulty medium by default, start 1
  or 2, team 1 and team 2, no starting objects; every slot starts with no money (starting money 0: nobody builds, the
  waves and Burton are the triggers'; the money comes from the triggers' bounties and income); victory by the
  triggers, no general's powers (general_powers off), every player's radar on from the start, as in Dota (radar on);
- the bases (one per start position, west and east, mirrored left to right): for each of America, China and the GLA a
  variant of the base drawn over the others (objectForSide), owned by the start position (teamStart<N>): the Command
  Center at the far edge and per corridor three tiers of towers (END-CORRIDORS-PLAN-ru.md 4.4), the garrisons of the
  Fire Bases and Bunkers inside from the first frame (objectContents); a hospital for every side next to the Command
  Center (map.ini's CorridorsHospital, indestructible, named Hospital<N>);
- three corridors (top, middle, bottom) between the bases, walled off from each other by cliffs, each with a spawn
  point per base (Spawn<Corridor><N>) and a linked waypoint path per base to the other base's Command Center
  (Path<Corridor><N>); the hero's spawn point next to each hospital (HeroSpawn<N>);
- the trigger set corridors.etg (waves, victory, Burton and his growth with his level, the money of kills and of
  the minute) and the map INI map.ini (Burton visible, his charges weaker against buildings, no power needed, the
  hospital, the hero's ten levels, named in the map's strings "Level 1" ... "Level 10", the shop of items next to each
  hospital (CorridorsShop, indestructible, named Shop<N>) and the items, named in the map's strings, and a kill's cash
  bounty floating only on the screen of the player who got it);
- the map's own audio (the editor's map.audio.add): Burton's respawn sound CorridorsRespawn (audio/CorridorsRespawn.wav,
  mono 16 bit PCM, from "Teleport In Arrival" by Qvantor, CC0: CREDITS.md).
Every size and number here is a first value, not checked: playtests and the balance runs tune them.

Coordinates are world units from the playable area's south-west corner, +y north (as map.place and the radar).
"""
import json
import os
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))

NAME = "Corridors"
WIDTH = 3000  # playable width (west to east)
HEIGHT = 1500  # playable height
BORDER_CELLS = 30
GROUND = 10.0  # the bases' and corridors' ground
WALL = 50.0  # the cliffs between the corridors
WALL_FEATHER = 10  # a sheer side: a cliff the pathfinder never crosses
WALL_TEXTURE = "CliffLargeType9"

BASE_DEPTH = 500  # each base: the first and last 500 units west to east; the corridors run between them
CORRIDORS = {"Top": 1250, "Middle": 750, "Bottom": 250}  # each corridor's centre line (y)
CORRIDOR_HALF_WIDTH = 130

# The west base (start position 1); the east base is its mirror image left to right (mirrored()).
START = (330, 750)
COMMAND_CENTER = (150, 750)
HOSPITAL = (150, 1020)
LEVELS = 10  # the hero's levels (map.ini's Rank blocks), each named in the map's strings
HERO_SPAWN = (300, 1020)  # within the hospital's healing radius (map.ini, 200)
SHOP = (250, 1220)  # the shop of items (map.ini's CorridorsShop): the hero's spawn point within its radius (250)
SHOP_TEMPLATE = "CorridorsShop"
# The shop's and the items' names in the map's strings (map.ini's labels).
SHOP_STRINGS = [
    ("MAP:CorridorsShop", "Shop"),
    ("MAP:CorridorsCamouflage", "Camouflage"),
    ("MAP:CorridorsHealKit", "Heal Kit"),
    ("MAP:CorridorsAirStrike", "Air Strike"),
    ("MAP:CorridorsBuyCamouflage", "&Camouflage"),
    ("MAP:CorridorsBuyCamouflageTooltip",
     "Burton is stealthed while he stands still and does not fire, as a stealth hero is. Passive: it works while he "
     "has it."),
    ("MAP:CorridorsBuyHealKit", "&Heal Kit"),
    ("MAP:CorridorsBuyHealKitTooltip", "Heals Burton by 150 at once. One use a purchase, up to 5."),
    ("MAP:CorridorsBuyAirStrike", "&Air Strike"),
    ("MAP:CorridorsBuyAirStrikeTooltip", "An A-10 missile strike where Burton points. Used again after 2 minutes."),
    ("MAP:CorridorsUseHealKit", "Heal Kit"),
    ("MAP:CorridorsUseHealKitTooltip", "Heals Burton by 150 at once."),
    ("MAP:CorridorsUseAirStrike", "Air Strike"),
    ("MAP:CorridorsUseAirStrikeTooltip", "An A-10 missile strike at the point. Ready again after 2 minutes."),
    ("MAP:CorridorsInventorySlot1", "Item &Z"),
    ("MAP:CorridorsInventorySlot2", "Item &X"),
    ("MAP:CorridorsInventorySlot3", "Item &C"),
]
SPAWN_X = 450  # each corridor's spawn point (on its centre line)
# The towers of a corridor by tier, from the far one (tier 1) to the base's entrance (tier 3): x, and for each side
# the objects there as (template, dy from the corridor's centre line, dx, contents).
TOWER_X = {1: 1150, 2: 850, 3: 560}
TOWER_DY = 75
FIRE_BASE = "AmericaFireBase"
BUNKER = "ChinaBunker"
TOWERS = {
    "America": {
        1: [(FIRE_BASE, TOWER_DY, 0, "AmericaInfantryRanger:2;AmericaInfantryMissileDefender:1")],
        2: [("AmericaPatriotBattery", TOWER_DY, 0, "")],
        3: [(FIRE_BASE, TOWER_DY, 0, "AmericaInfantryRanger:2;AmericaInfantryMissileDefender:2"),
            ("AmericaPatriotBattery", -TOWER_DY, 0, "")],
    },
    "China": {
        1: [(BUNKER, TOWER_DY, 0, "ChinaInfantryRedguard:3;ChinaInfantryTankHunter:2")],
        2: [("ChinaGattlingCannon", TOWER_DY, 0, "")],
        3: [("ChinaGattlingCannon", TOWER_DY, 0, ""),
            (BUNKER, -TOWER_DY, 0, "ChinaInfantryRedguard:3;ChinaInfantryTankHunter:2")],
    },
    "GLA": {
        1: [("GLAStingerSite", TOWER_DY, 0, "")],
        2: [("GLAStingerSite", TOWER_DY, 0, ""), ("GLATunnelNetwork", -TOWER_DY, 0, "")],
        3: [("GLATunnelNetwork", TOWER_DY, 0, ""), ("GLAStingerSite", -TOWER_DY, 0, ""),
            ("GLAStingerSite", -TOWER_DY, -90, "")],
    },
}
COMMAND_CENTERS = {"America": "AmericaCommandCenter", "China": "ChinaCommandCenter", "GLA": "GLACommandCenter"}
HOSPITAL_TEMPLATE = "CorridorsHospital"

# The map's own audio: (event, kind, file in audio/).
AUDIO = [("CorridorsRespawn", "sound", "CorridorsRespawn.wav")]

# Each base's waves attack-move along their corridor's path from their spawn point to the other base's Command Center:
# along the corridor's centre line (side 1 a little south of it, side 2 a little north, so the two paths never share a
# waypoint), then the outer corridors turn to the Command Center in the other base.
PATH_OFFSET = 15
PATH_END_BEFORE_COMMAND_CENTER = 110


def mirrored(point):
    return (WIDTH - point[0], point[1])


def path_points(corridor):
    """Start position 1's path of a corridor, west to east."""
    y = CORRIDORS[corridor] - PATH_OFFSET
    center_x, center_y = mirrored(COMMAND_CENTER)
    end = (center_x - PATH_END_BEFORE_COMMAND_CENTER, center_y)
    points = [(SPAWN_X + 20, y), (WIDTH / 2, y), (WIDTH - BASE_DEPTH + 30, y)]
    if corridor != "Middle":
        turn_y = center_y + (250 if y > center_y else -250)
        points.append((WIDTH - 300, turn_y))
        end = (end[0] + 30, center_y + (90 if y > center_y else -90))
    points.append(end)
    return points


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
        note = data.get("note", data.get("error", ""))
        print("%d %s %s" % (status, parts[0], note[:160]))
        if status != 200 or not data.get("ok", False):
            raise SystemExit("refused: %s (%s)" % ("\t".join(part[:200] for part in parts), json.dumps(data)[:400]))
        return data


def read_text(path):
    with open(path, encoding="utf-8") as source:
        return source.read()


def map_ini_text(probe_ini=None):
    text = read_text(os.path.join(HERE, "map.ini"))
    if probe_ini:
        text += "\n" + read_text(probe_ini)
    return text


def trigger_text(probe_etg=None, ea_path_orders=False):
    text = read_text(os.path.join(HERE, "corridors.etg"))
    if ea_path_orders:
        text += ('\ntrigger "EA path orders" category "Waves" {\n  events {\n    map.init()\n  }\n  actions {\n'
                 '    trigger.enable(trigger("Waves go on ahead"), false)\n  }\n}\n')
    if probe_etg:
        text += "\n" + read_text(probe_etg)
    return text


def rect(x0, y0, x1, y1):
    return "rect:%d,%d,%d,%d" % (x0, y0, x1, y1)


def walls():
    """The cliffs between the corridors and along the map's north and south edges, between the bases."""
    edges = sorted(CORRIDORS.values())
    bands = [(-BORDER_CELLS * 10, edges[0] - CORRIDOR_HALF_WIDTH)]
    for low, high in zip(edges, edges[1:]):
        bands.append((low + CORRIDOR_HALF_WIDTH, high - CORRIDOR_HALF_WIDTH))
    bands.append((edges[-1] + CORRIDOR_HALF_WIDTH, HEIGHT + BORDER_CELLS * 10))
    return [rect(BASE_DEPTH, low, WIDTH - BASE_DEPTH, high) for low, high in bands]


def place(agent, template, point, angle, start, side="", contents="", indestructible=False, name=""):
    agent.command("map.place", template, "%d" % round(point[0]), "%d" % round(point[1]), "%g" % angle,
                  "teamStart%d" % start)
    if name:
        agent.command("selection.property", "objectName", "string", name)
    if side:
        agent.command("selection.property", "objectForSide", "string", side)
    if contents:
        agent.command("selection.property", "objectContents", "string", contents)
    if indestructible:
        agent.command("selection.property", "objectIndestructible", "bool", "1")


def waypoint(agent, name, point):
    """A waypoint at the point, linked from the selected waypoint (when one is selected); it is selected then."""
    agent.command("map.click_right", "%d" % round(point[0]), "%d" % round(point[1]), "")
    agent.command("selection.property", "waypointName", "string", name)


def base(agent, start):
    """The base of a start position: 1 the west one as the constants say, 2 its mirror image."""
    at = (lambda point: point) if start == 1 else mirrored
    angle = 0.0 if start == 1 else 3.14159
    for side, template in COMMAND_CENTERS.items():
        place(agent, template, at(COMMAND_CENTER), angle, start, side)
    place(agent, HOSPITAL_TEMPLATE, at(HOSPITAL), angle, start, indestructible=True, name="Hospital%d" % start)
    place(agent, SHOP_TEMPLATE, at(SHOP), angle, start, indestructible=True, name="Shop%d" % start)
    for side, tiers in TOWERS.items():
        for tier, towers in tiers.items():
            for corridor_y in CORRIDORS.values():
                for template, dy, dx, contents in towers:
                    place(agent, template, at((TOWER_X[tier] + dx, corridor_y + dy)), angle, start, side, contents)


def waypoints(agent, start):
    at = (lambda point: point) if start == 1 else mirrored
    agent.command("placement.waypoint")
    agent.command("selection.set", "")
    waypoint(agent, "HeroSpawn%d" % start, at(HERO_SPAWN))
    for corridor, y in CORRIDORS.items():
        agent.command("selection.set", "")
        waypoint(agent, "Spawn%s%d" % (corridor, start), at((SPAWN_X, y)))
        agent.command("selection.set", "")
        for index, point in enumerate(path_points(corridor)):
            if start == 2:
                point = (point[0], point[1] + 2 * PATH_OFFSET if index < 3 else point[1])
            suffix = "" if index == 0 else "_%d" % (index + 1)
            waypoint(agent, "Path%s%d%s" % (corridor, start, suffix), at(point))
    agent.command("selection.set", "")
    agent.command("placement.cancel")


def slot_rules(agent):
    def set_slot(position, *pairs):
        for column, value in zip(pairs[::2], pairs[1::2]):
            agent.command("map.slots.set", str(position), column, value)

    for _ in range(3):
        agent.command("map.slots.add")
    set_slot(0, "controller", "human", "controller_locked", "1", "factions", "FactionAmerica", "faction_hidden", "1",
             "start_positions", "none", "teams", "1;2", "starting_objects", "none", "starting_money", "0")
    for position in (1, 2):
        set_slot(position, "controller", "map", "controller_locked", "1", "factions",
                 "FactionAmerica;FactionChina;FactionGLA", "difficulty", "medium", "start_positions", "1;2", "teams",
                 str(position), "starting_objects", "none", "starting_money", "0")
    agent.command("map.rules.set", "victory", "triggers")
    agent.command("map.rules.set", "general_powers", "off")
    agent.command("map.rules.set", "radar", "on")
    problem = agent.get("/map/slots")["slot_rules"]["problem"]
    if problem:
        raise SystemExit("slot rules: %s" % problem)


def build(agent, user_maps):
    agent.command("maps.user", user_maps)
    texture = agent.get("/new_map")["new_map"]["texture"]
    agent.command("map.new", NAME, str(WIDTH // 10), str(HEIGHT // 10), str(BORDER_CELLS), "%g" % GROUND, texture, "2",
                  "replace")
    agent.command("map.start", "1", "%d,%d" % START)
    agent.command("map.start", "2", "%d,%d" % mirrored(START))
    for shape in walls():
        agent.command("terrain.height", shape, "set", "%g" % WALL, str(WALL_FEATHER))
        agent.command("terrain.paint", shape, WALL_TEXTURE)
    # The names of the hero's levels before the INI that names them (map.ini's Rank blocks: the general's powers
    # window shows the level's name as its title).
    for level in range(1, LEVELS + 1):
        agent.command("map.str.set", "MAP:CorridorsLevel%d" % level, "Level %d" % level)
    for label, text in SHOP_STRINGS:
        agent.command("map.str.set", label, text)
    agent.command("map.ini.set", map_ini_text())
    for start in (1, 2):
        base(agent, start)
    for start in (1, 2):
        waypoints(agent, start)
    agent.command("triggers.set_all_text", trigger_text())
    for event, kind, file_name in AUDIO:
        agent.command("map.audio.add", event, kind, os.path.join(HERE, "audio", file_name))
    slot_rules(agent)
    agent.command("map.save_as", NAME, "replace")
    return os.path.join(user_maps, NAME, NAME + ".endmap")


def probe_waypoints(text):
    """The --waypoints argument "Name=x,y;Name=x,y" as (name, (x, y)) pairs."""
    points = []
    for item in filter(None, text.split(";")):
        name, coordinates = item.split("=")
        x, y = coordinates.split(",")
        points.append((name, (float(x), float(y))))
    return points


def probe_objects(text):
    """The --objects argument "Template,x,y,start,Name;..." as (template, (x, y), start, name) tuples."""
    objects = []
    for item in filter(None, text.split(";")):
        template, x, y, start, name = item.split(",")
        objects.append((template, (float(x), float(y)), int(start), name))
    return objects


def test_copy(agent, base_path, user_maps, probe_etg, probe_ini, waypoints_text=None, ea_path_orders=False,
              objects_text=None):
    """The map with a probe's triggers and INI after its own (and its waypoints and objects; EA's path orders), saved
    under its name in another user Maps folder."""
    agent.command("maps.user", user_maps)
    agent.command("map.open", base_path)
    if probe_ini:
        agent.command("map.ini.set", map_ini_text(probe_ini))
    if probe_etg or ea_path_orders:
        agent.command("triggers.set_all_text", trigger_text(probe_etg, ea_path_orders))
    if waypoints_text:
        agent.command("placement.waypoint")
        for name, point in probe_waypoints(waypoints_text):
            agent.command("selection.set", "")
            waypoint(agent, name, point)
        agent.command("selection.set", "")
        agent.command("placement.cancel")
    if objects_text:
        for template, point, start, name in probe_objects(objects_text):
            place(agent, template, point, 0.0, start, name=name)
    agent.command("map.save_as", NAME, "replace")
    return os.path.join(user_maps, NAME, NAME + ".endmap")


def copy_arguments(argv):
    """The arguments without the --copy <folder> <probe.etg> <probe.ini> [--waypoints <text>] [--objects <text>]
    [--ea-path-orders] groups, and the groups (absolute paths, None for "-", then the waypoints' text or None, then
    whether EA's path orders, then the objects' text or None)."""
    arguments, copies = [], []
    index = 0
    while index < len(argv):
        if argv[index] == "--copy" and index + 3 < len(argv):
            group = [os.path.abspath(part) if part != "-" else None for part in argv[index + 1:index + 4]]
            index += 4
            waypoints_text = None
            if index + 1 < len(argv) and argv[index] == "--waypoints":
                waypoints_text = argv[index + 1]
                index += 2
            objects_text = None
            if index + 1 < len(argv) and argv[index] == "--objects":
                objects_text = argv[index + 1]
                index += 2
            ea_path_orders = index < len(argv) and argv[index] == "--ea-path-orders"
            if ea_path_orders:
                index += 1
            copies.append(tuple(group) + (waypoints_text, ea_path_orders, objects_text))
        else:
            arguments.append(argv[index])
            index += 1
    return arguments, copies


def main(argv):
    argv, copies = copy_arguments(argv)
    if len(argv) != 5:
        sys.stderr.write(__doc__)
        return 2
    cli, zh_data, generals_data, user_maps = argv[1], argv[2], argv[3], os.path.abspath(argv[4])
    os.makedirs(user_maps, exist_ok=True)
    work = tempfile.mkdtemp(prefix="corridors-map-")
    port = free_port()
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
        path = build(agent, user_maps)
        print("saved %s" % path)
        for copy_maps, probe_etg, probe_ini, waypoints_text, ea_path_orders, objects_text in copies:
            os.makedirs(copy_maps, exist_ok=True)
            print("saved %s" % test_copy(agent, path, copy_maps, probe_etg, probe_ini, waypoints_text, ea_path_orders,
                                         objects_text))
    finally:
        server.terminate()
        server.wait()
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
