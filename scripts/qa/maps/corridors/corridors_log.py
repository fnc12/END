#!/usr/bin/env python3
"""Counts in a headless game's log for run-corridors-map-tests-macos.sh.

    corridors_log.py near <log> <frame> <template regex> <x> <y> <radius>
        how many objects of the templates stand within the radius of x,y at that frame, not inside anything
        ("TEST_MAP track_object" lines of -testMapTrackObjects)
    corridors_log.py deaths <log> <victim owner> <victim template regex> <killer template regex> <x0> <x1> <y0> <y1>
        how many objects of the owner and templates were killed by an object of the killer templates inside the box
        ("TEST_MAP death" lines of -testMapDeathLog)
    corridors_log.py first <log> <template regex> <after frame>
        the first frame after that frame an object of the templates is tracked that was not tracked before it, and its
        position: "<frame> <x> <y>" ("none" when there is none)
    corridors_log.py spread <log> <template regex> <x> <y> <radius> <wave frame> <last frame>
        how far apart the units of one wave stay: the wave is the objects of the templates first tracked in the first
        tracked frame after the wave frame within the radius of x,y (its spawn point); the smallest distance between two
        of them in any tracked frame from then to the last frame, both on the map and not inside anything:
        "<distance> <frame> <count>" (the wave's size), "none" when the wave has fewer than two units

The regular expressions match the whole template name.
"""
import math
import re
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


def main(argv):
    commands = {"near": (near, 6), "deaths": (deaths, 8), "first": (first, 3), "spread": (spread, 7)}
    if len(argv) < 2 or argv[1] not in commands or len(argv) != commands[argv[1]][1] + 2:
        sys.stderr.write(__doc__)
        return 2
    function, _ = commands[argv[1]]
    print(function(*argv[2:]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
