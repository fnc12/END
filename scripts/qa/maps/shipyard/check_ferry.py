#!/usr/bin/env python3
"""Checks of a computer's ship invasion transport after it landed (ai_additions.py, step 6), on a game's TEST_MAP lines.

    check_ferry.py <log> <computer player> <local command center template> [--waves N]

The game ran with -testMapListObjects naming EndShipTransport, EndTechShipyard and the local player's command center,
and -testMapTrackObjects (TEST_MAP track_object lines every few frames). A landing is a track sample of one of the
computer's transports that has no passenger any more while the one before had some, within LANDING_RADIUS of the local
player's command center (where it was at the first sample). The checks (PASS / FAIL lines, exit code the failures):
  - the computer's invasion landed in the local player's base (the precondition);
  - after each landing the transport left: within RETURN_FRAMES it was within HOME_RADIUS of a shipyard the computer held
    then (else of its first sample, where it was built), or it was destroyed on the way. Before 15/12/2026 it stayed in
    the enemy's base, empty, for the rest of the game (the owner's playtest on Bay of Pigs);
  - no sample of an empty transport of the computer in the local player's base later than RETURN_FRAMES after a landing;
  - with --waves N: one transport landed N times (it came home, took the next wave on board and came back).
"""
import math
import re
import sys

LANDING_RADIUS = 1000.0  # the local player's base: [Skirmish]EnemyInnerPerimeter, where the invasion unloads
HOME_RADIUS = 450.0  # at a shipyard: its hangar is 112 from the water, a transport stops round it
RETURN_FRAMES = 30 * 120  # two minutes: the way back across the sea at the transport's speed

failures = 0


def report(ok, text):
    global failures
    print("%s  %s" % ("PASS" if ok else "FAIL", text))
    failures += not ok


def read_tracks(log):
    tracks = []
    for line in open(log, encoding="latin-1"):
        if not line.startswith("TEST_MAP track_object "):
            continue
        fields = dict(re.findall(r"(\w+)=('[^']*'|\S+)", line[len("TEST_MAP track_object "):]))
        fields = {key: value.strip("'") for key, value in fields.items()}
        for key in ("x", "y"):
            fields[key] = float(fields[key])
        for key in ("frame", "passengers"):
            fields[key] = int(fields[key])
        tracks.append(fields)
    return tracks


def distance(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def main(argv):
    if len(argv) not in (4, 6) or (len(argv) == 6 and argv[4] != "--waves"):
        sys.stderr.write(__doc__)
        return 100
    log, computer, command_center = argv[1], argv[2], argv[3]
    waves = int(argv[5]) if len(argv) == 6 else 0
    tracks = read_tracks(log)
    centers = [t for t in tracks if t["template"] == command_center and t["player_name"] != computer]
    if not centers:
        report(False, "the local player's %s is in the track lines" % command_center)
        return failures
    first_frame = min(t["frame"] for t in centers)
    enemy = [(t["x"], t["y"]) for t in centers if t["frame"] == first_frame][0]
    transports = {}
    for t in tracks:
        if t["template"] == "EndShipTransport" and t["player_name"] == computer:
            transports.setdefault(t["id"], []).append(t)
    shipyards = {}  # frame -> the computer's shipyards then
    for t in tracks:
        if t["template"] == "EndTechShipyard" and t["player_name"] == computer:
            shipyards.setdefault(t["frame"], []).append((t["x"], t["y"]))
    last_frame = max(t["frame"] for t in tracks)

    landings = []  # (transport id, frame, x, y)
    for identifier, samples in transports.items():
        for before, sample in zip(samples, samples[1:]):
            if before["passengers"] > 0 and sample["passengers"] == 0 and \
                    distance((sample["x"], sample["y"]), enemy) <= LANDING_RADIUS:
                landings.append((identifier, sample["frame"], sample["x"], sample["y"]))
    report(bool(landings), "the computer's invasion landed in the local player's base (%d landings: %s)" % (
        len(landings), ", ".join("transport %s at frame %d (%.0f,%.0f)" % landing for landing in landings) or "none"))

    for identifier, frame, x, y in landings:
        samples = transports[identifier]
        later = [s for s in samples if frame < s["frame"] <= frame + RETURN_FRAMES]
        home = None
        for s in later:
            homes = shipyards.get(s["frame"]) or [(samples[0]["x"], samples[0]["y"])]
            if min(distance((s["x"], s["y"]), h) for h in homes) <= HOME_RADIUS:
                home = s
                break
        gone = samples[-1]["frame"] < min(frame + RETURN_FRAMES, last_frame)
        if home is not None:
            report(True, "transport %s, landed at frame %d, was home at frame %d (%.0f,%.0f), %.0f from where it "
                         "landed" % (identifier, frame, home["frame"], home["x"], home["y"],
                                     distance((home["x"], home["y"]), (x, y))))
        elif gone:
            report(True, "transport %s, landed at frame %d, was destroyed at frame %d on its way" % (
                identifier, frame, samples[-1]["frame"]))
        elif frame + RETURN_FRAMES > last_frame:
            print("INFO  transport %s landed at frame %d, too late in the game to check its way home" % (identifier, frame))
        else:
            end = later[-1] if later else samples[-1]
            report(False, "transport %s, landed at frame %d at (%.0f,%.0f), went home within %d frames (at frame %d it "
                          "was at (%.0f,%.0f), %.0f from the local player's command center, %d passengers)" % (
                              identifier, frame, x, y, RETURN_FRAMES, end["frame"], end["x"], end["y"],
                              distance((end["x"], end["y"]), enemy), end["passengers"]))

    idle = [s for samples in transports.values() for s in samples
            if s["passengers"] == 0 and distance((s["x"], s["y"]), enemy) <= LANDING_RADIUS and
            any(s["frame"] > frame + RETURN_FRAMES for _, frame, _, _ in landings if frame <= s["frame"]) and
            not any(frame <= s["frame"] <= frame + RETURN_FRAMES for _, frame, _, _ in landings)]
    report(not idle, "no empty transport of the computer stays in the local player's base after it landed%s" % (
        "" if not idle else " (%d samples, the last at frame %d (%.0f,%.0f))" % (
            len(idle), idle[-1]["frame"], idle[-1]["x"], idle[-1]["y"])))

    if waves:
        most = max((sum(1 for landing in landings if landing[0] == identifier) for identifier in transports), default=0)
        report(most >= waves, "one transport brought %d waves or more (most by one transport: %d)" % (waves, most))
    return failures


if __name__ == "__main__":
    sys.exit(main(sys.argv))
