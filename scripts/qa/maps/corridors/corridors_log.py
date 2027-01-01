#!/usr/bin/env python3
"""Counts in a headless game's log for run-corridors-map-tests-macos.sh.

    corridors_log.py near <log> <frame> <template regex> <x> <y> <radius>
        how many objects of the templates stand within the radius of x,y at that frame, not inside anything
        ("TEST_MAP track_object" lines of -testMapTrackObjects)
    corridors_log.py deaths <log> <victim owner> <victim template regex> <killer template regex> <x0> <x1> <y0> <y1>
        how many objects of the owner and templates were killed by an object of the killer templates inside the box
        ("TEST_MAP death" lines of -testMapDeathLog)
    corridors_log.py bounties <log> <percent> <structure bounty> <structure template regex> <teams>
        what the map's bounties ("Money rules", corridors.etg) paid each player of the teams ("player0,player1;player2")
        by the deaths of the log: for each object killed by an enemy's object, not one still being built, the killer's
        player the percent of its cost, rounded up (EA's cash bounty), and for each structure of the templates so
        killed every player of the killer's team the structure bounty: "player0=<money> player1=<money> ..." in the
        teams' order
    corridors_log.py kill_bounties <log> <percent> <teams> <player>
        the cash bounties of the player's kills by the deaths of the log, as bounties counts them without the structure
        bounty (the money EA's cash bounty floats over the killer): "<count> <money>"
    corridors_log.py bounty_texts <log> <viewer>
        the cash bounty texts the viewer was shown ("TEST_MAP floating_text" lines of -testMapFloatingTextLog in the
        frame of a death with a killer: a money crate's text comes in another frame) and the money they show (the
        number of each +$N): "<count> <money>"; with viewer "*" anybody's
    corridors_log.py first <log> <template regex> <after frame>
        the first frame after that frame an object of the templates is tracked that was not tracked before it, and its
        position: "<frame> <x> <y>" ("none" when there is none)
    corridors_log.py spread <log> <template regex> <x> <y> <radius> <wave frame> <last frame>
        how far apart the units of one wave stay: the wave is the objects of the templates first tracked in the first
        tracked frame after the wave frame within the radius of x,y (its spawn point); the smallest distance between two
        of them in any tracked frame from then to the last frame, both on the map and not inside anything:
        "<distance> <frame> <count>" (the wave's size), "none" when the wave has fewer than two units
    corridors_log.py route <log> <template regex> <x> <y>
        the way of the object of the templates first tracked within 30 of x,y: "<highest z> <its frame> <last x>
        <last y>" (the corridors' ground is 10 high, the cliffs' tops 50: above it the unit climbed), "none" without one
    corridors_log.py backtracks <trace.sqlite> <epsilon>
        in a replay's trace (scripts/qa/replays/trace-replay-macos.sh with -replayTracePositions 15), the moments a
        wave unit walking its corridor's path (attack-follow, AI_ATTACKFOLLOW_WAYPOINT_PATH_AS_INDIVIDUALS) between the
        bases with no victim (a fight over or none) is more than epsilon back along its corridor (west to east for
        start 1, east to west for start 2) from the farthest it got since it last fought: it walks back.
        "<count> <samples walking> <first: object frame x>"
    corridors_log.py levels <trace.sqlite> <player name>
        in a replay's trace, when the player's general reached each level (Burton's level on the map, map.ini "The
        hero's levels"), in game time from the match's start (the trace's frames per second):
        "<level>@<minutes>:<seconds> ..." in the order reached, "none" without a level gained in the trace

The regular expressions match the whole template name.
"""
import math
import re
import sqlite3
import sys

FIELD = re.compile(r"(\w+)=('[^']*'|\S+)")


def lines(path, kind):
    prefix = "TEST_MAP %s " % kind
    with open(path, encoding="utf-8", errors="replace") as log:
        for line in log:
            if line.startswith(prefix):
                yield {key: value.strip("'") for key, value in FIELD.findall(line[len(prefix):])}


def near(path, frame, templates, x, y, radius):
    pattern = re.compile(templates)
    count = 0
    for fields in lines(path, "track_object"):
        if fields["frame"] != frame or fields["contained"] != "no" or not pattern.fullmatch(fields["template"]):
            continue
        if math.hypot(float(fields["x"]) - float(x), float(fields["y"]) - float(y)) <= float(radius):
            count += 1
    return count


def deaths(path, owner, victims, killers, x0, x1, y0, y1):
    victim_pattern = re.compile(victims)
    killer_pattern = re.compile(killers)
    count = 0
    for fields in lines(path, "death"):
        if fields["owner"] != owner or not victim_pattern.fullmatch(fields["template"]):
            continue
        if not killer_pattern.fullmatch(fields["killer_template"]):
            continue
        if float(x0) <= float(fields["x"]) <= float(x1) and float(y0) <= float(fields["y"]) <= float(y1):
            count += 1
    return count


def bounties(path, percent, structure_bounty, structures, teams):
    structure_pattern = re.compile(structures)
    team_of = {}
    for index, team in enumerate(teams.split(";")):
        for player in team.split(","):
            team_of[player] = index
    paid = {player: 0 for player in team_of}
    for fields in lines(path, "death"):
        killer, owner = fields["killer_owner"], fields["owner"]
        if killer not in team_of or owner not in team_of or team_of[killer] == team_of[owner]:
            continue
        if fields["under_construction"] == "yes":
            continue
        paid[killer] += (int(fields["cost"]) * int(percent) + 99) // 100
        if structure_pattern.fullmatch(fields["template"]):
            for player, team in team_of.items():
                if team == team_of[killer]:
                    paid[player] += int(structure_bounty)
    return " ".join("%s=%d" % (player, money) for player, money in paid.items())


def kill_bounties(path, percent, teams, player):
    team_of = {}
    for index, team in enumerate(teams.split(";")):
        for team_player in team.split(","):
            team_of[team_player] = index
    count = 0
    money = 0
    for fields in lines(path, "death"):
        killer, owner = fields["killer_owner"], fields["owner"]
        if killer != player or owner not in team_of or killer not in team_of or team_of[killer] == team_of[owner]:
            continue
        if fields["under_construction"] == "yes":
            continue
        bounty = (int(fields["cost"]) * int(percent) + 99) // 100
        if bounty > 0:
            count += 1
            money += bounty
    return "%d %d" % (count, money)


def bounty_texts(path, viewer):
    kill_frames = {fields["frame"] for fields in lines(path, "death") if fields["killer"] != "0"}
    count = 0
    money = 0
    for fields in lines(path, "floating_text"):
        if viewer != "*" and fields["viewer"] != viewer:
            continue
        if fields["frame"] not in kill_frames:
            continue
        count += 1
        digits = re.search(r"\d+", fields["text"])
        money += int(digits.group(0)) if digits else 0
    return "%d %d" % (count, money)


def first(path, templates, after):
    pattern = re.compile(templates)
    seen = set()
    for fields in lines(path, "track_object"):
        if not pattern.fullmatch(fields["template"]):
            continue
        if int(fields["frame"]) > int(after) and fields["id"] not in seen:
            return "%s %s %s" % (fields["frame"], fields["x"], fields["y"])
        seen.add(fields["id"])
    return "none"


def spread(path, templates, x, y, radius, wave_frame, last_frame):
    pattern = re.compile(templates)
    positions = {}  # frame: {id: (x, y)}
    for fields in lines(path, "track_object"):
        frame = int(fields["frame"])
        if frame <= int(wave_frame) or frame > int(last_frame) or not pattern.fullmatch(fields["template"]):
            continue
        if fields["contained"] != "no":
            continue
        positions.setdefault(frame, {})[fields["id"]] = (float(fields["x"]), float(fields["y"]))
    if not positions:
        return "none"
    first_frame = min(positions)
    wave = [unit for unit, (unit_x, unit_y) in positions[first_frame].items()
            if math.hypot(unit_x - float(x), unit_y - float(y)) <= float(radius)]
    if len(wave) < 2:
        return "none"
    smallest = None
    for frame in sorted(positions):
        standing = [positions[frame][unit] for unit in wave if unit in positions[frame]]
        for index, first_position in enumerate(standing):
            for second_position in standing[index + 1:]:
                distance = math.dist(first_position, second_position)
                if smallest is None or distance < smallest[0]:
                    smallest = (distance, frame)
    if smallest is None:
        return "none"
    return "%.1f %d %d" % (smallest[0], smallest[1], len(wave))


def route(path, templates, x, y):
    pattern = re.compile(templates)
    unit = None
    highest = None
    last = None
    for fields in lines(path, "track_object"):
        if not pattern.fullmatch(fields["template"]):
            continue
        if unit is None and math.hypot(float(fields["x"]) - float(x), float(fields["y"]) - float(y)) <= 30.0:
            unit = fields["id"]
        if fields["id"] != unit:
            continue
        z = float(fields["z"])
        if highest is None or z > highest[0]:
            highest = (z, fields["frame"])
        last = (fields["x"], fields["y"])
    if unit is None:
        return "none"
    return "%.1f %s %s %s" % (highest[0], highest[1], last[0], last[1])


ATTACK_FOLLOW_PATH_STATE = "31"  # AI_ATTACKFOLLOW_WAYPOINT_PATH_AS_INDIVIDUALS (AIStateMachine.h)
BASES_WEST_X = 560  # between the bases: the corridors' first towers
BASES_EAST_X = 2440
TRACE_STEP = 15  # the run's -replayTracePositions


def backtracks(trace, epsilon):
    database = sqlite3.connect("file:%s?mode=ro" % trace, uri=True)
    rows = database.execute(
        "select m.object_id, m.frame, m.x, m.victim_id, m.ai_state, p.start_position from movements m "
        "join objects o on o.object_id = m.object_id join players p on p.player_index = o.player_index "
        "where p.start_position >= 0 order by m.object_id, m.frame").fetchall()
    # Per unit, its runs of samples walking the path with no victim, one after the other (the trace's step apart):
    # how far along its corridor it got in the run, and every sample more than epsilon back from there.
    behind = []
    walking = 0
    previous_frames = {}
    farthest = {}
    for object_id, frame, x, victim_id, ai_state, start_position in rows:
        walks_on = (ai_state == ATTACK_FOLLOW_PATH_STATE and victim_id is None and BASES_WEST_X <= x <= BASES_EAST_X)
        along = x if start_position == 0 else -x
        previous_frame = previous_frames.get(object_id)
        previous_frames[object_id] = frame
        if not walks_on:
            farthest.pop(object_id, None)
            continue
        walking += 1
        if object_id not in farthest or frame - previous_frame > TRACE_STEP:
            farthest[object_id] = along
        elif farthest[object_id] - along > float(epsilon):
            behind.append((object_id, frame, x))
            farthest[object_id] = along
        else:
            farthest[object_id] = max(farthest[object_id], along)
    first_one = "%d %d %d" % behind[0] if behind else "-"
    return "%d %d %s" % (len(behind), walking, first_one)


def levels(trace, player_name):
    database = sqlite3.connect("file:%s?mode=ro" % trace, uri=True)
    frames_per_second = int(database.execute("select value from meta where key = 'frames_per_second'").fetchone()[0])
    rows = database.execute(
        "select r.rank_level, r.frame from ranks r join players p on p.player_index = r.player_index "
        "where p.name = ? order by r.sequence", (player_name,)).fetchall()
    reached = []
    for level, frame in rows:
        seconds = frame // frames_per_second
        reached.append("%d@%d:%02d" % (level, seconds // 60, seconds % 60))
    return " ".join(reached) if reached else "none"


def main(argv):
    commands = {"near": (near, 6), "deaths": (deaths, 8), "bounties": (bounties, 5),
                "kill_bounties": (kill_bounties, 4), "bounty_texts": (bounty_texts, 2), "first": (first, 3),
                "spread": (spread, 7),
                "route": (route, 4), "backtracks": (backtracks, 2),
                "levels": (levels, 2)}
    if len(argv) < 2 or argv[1] not in commands or len(argv) != commands[argv[1]][1] + 2:
        sys.stderr.write(__doc__)
        return 2
    function, _ = commands[argv[1]]
    print(function(*argv[2:]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
