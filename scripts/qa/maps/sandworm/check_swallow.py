#!/usr/bin/env python3
"""Checks the logs of run-sandworm-map-tests-macos.sh (END-SANDWORM-PLAN.md 4.2, 10).

    check_swallow.py <swallowed.log> <normal.log> <track interval>

Both games place the same units (swallow-test.json) and kill the same ones at the same frames (-testMapKill),
SWALLOWED in the first, NORMAL in the second; every object is tracked (-testMapTrackObjects) every <track interval>
frames, every sound logged (-testMapAudioLog). For each kill, "before" is the last tracking before its frame and
"after" every tracking from two intervals after it on; what a death leaves is what appears near the victim.
Prints one line per check and exits with the number of failed checks.
"""
import re
import sys

FIELD = re.compile(r"(\w+)=('[^']*'|\S+)")
INFANTRY_VOICE = "RangerVoiceDie"
VEHICLE_CRUNCH = "CarCrush"
NEAR = 200.0  # world units around a victim where what its death leaves would be
# What each kill must hold or be when it dies: (name, check, text).
SETUP = [
    ("SwHumvee", lambda victim, held: len(held) == 2, "carries its two riders"),
    ("SwOverlord", lambda victim, held: len(held) == 1, "carries its gattling cannon"),
    ("SwHelicopter", lambda victim, held: float(victim["z"]) - float(victim["ground_z"]) < 5.0, "stands on the ground"),
    ("AmericaJetRaptor", lambda victim, held: float(victim["z"]) - float(victim["ground_z"]) < 5.0,
     "is parked on the ground"),
]
# The sounds each kill frame must have when swallowed: {name of a killed unit: (voices, crunches)} by its frame.
SWALLOWED_SOUNDS = {"SwRanger": (INFANTRY_VOICE, 1), "SwHumvee": (VEHICLE_CRUNCH, 1), "SwOverlord": (VEHICLE_CRUNCH, 1),
                    "SwHelicopter": (VEHICLE_CRUNCH, 1), "AmericaJetRaptor": (VEHICLE_CRUNCH, 1)}


def fields(line):
    return {key: value.strip("'") for key, value in FIELD.findall(line)}


class GameLog:
    def __init__(self, path):
        self.kills = []
        self.tracked = {}  # frame -> {id: fields}
        self.audio = []
        self.swallowModules = []
        self.swallowSummary = None
        self.finished = False
        with open(path, encoding="utf-8", errors="replace") as log:
            for line in log:
                if not line.startswith("TEST_MAP "):
                    continue
                kind = line.split()[1]
                values = fields(line)
                if kind == "kill":
                    self.kills.append(values)
                elif kind == "track_object":
                    self.tracked.setdefault(int(values["frame"]), {})[values["id"]] = values
                elif kind == "audio":
                    self.audio.append(values)
                elif kind == "swallow_modules":
                    self.swallowModules.append(values)
                elif kind == "swallow_modules_summary":
                    self.swallowSummary = values
                elif kind == "ok":
                    self.finished = True

    def soundsAt(self, frame, event):
        return sum(1 for sound in self.audio if int(sound["frame"]) == frame and sound["event"] == event)

    def lastTrackingBefore(self, frame):
        frames = [tracked for tracked in self.tracked if tracked < frame]
        return self.tracked[max(frames)] if frames else {}

    def trackingsFrom(self, frame):
        return [self.tracked[tracked] for tracked in sorted(self.tracked) if tracked >= frame]


class Checks:
    def __init__(self):
        self.failed = 0

    def check(self, passed, text):
        print(f"{'PASS' if passed else 'FAIL'} {text}")
        if not passed:
            self.failed += 1


class Death:
    """One kill: the victim before it, what it held, and what appeared near it after."""

    def __init__(self, game, kill, interval):
        self.name = kill["name"]
        self.frame = int(kill["frame"])
        before = game.lastTrackingBefore(self.frame)
        self.victim = before.get(kill["id"])
        # What it held: the objects contained before the kill that are gone with it (a Humvee's riders, the cannon).
        after = game.trackingsFrom(self.frame + 2 * interval)
        carries = self.victim is not None and int(self.victim["passengers"]) > 0
        self.held = [objectId for objectId, values in before.items()
                     if carries and values["contained"] == "yes" and self.isNear(values) and
                     not any(objectId in tracking for tracking in after)]
        self.stays = any(kill["id"] in tracking for tracking in after)
        self.heldLeft = [objectId for objectId in self.held if any(objectId in tracking for tracking in after)]
        self.remains = sorted({values["template"] for tracking in game.trackingsFrom(self.frame)
                               for objectId, values in tracking.items()
                               if objectId not in before and self.isNear(values)})

    def isNear(self, values):
        return self.victim is not None and abs(float(values["x"]) - float(self.victim["x"])) < NEAR and \
            abs(float(values["y"]) - float(self.victim["y"])) < NEAR


def main():
    if len(sys.argv) != 4:
        print(__doc__.strip(), file=sys.stderr)
        return 100
    swallowed = GameLog(sys.argv[1])
    normal = GameLog(sys.argv[2])
    interval = int(sys.argv[3])
    checks = Checks()

    for name, game in (("swallowed", swallowed), ("normal", normal)):
        checks.check(game.finished, f"{name}: the game ran all its frames")
        checks.check(len(game.kills) == len(SWALLOWED_SOUNDS), f"{name}: {len(SWALLOWED_SOUNDS)} kills "
                     f"({len(game.kills)})")
        checks.check(bool(game.tracked), f"{name}: the objects tracked")
    if checks.failed:
        return checks.failed

    swallowedDeaths = {kill["name"]: Death(swallowed, kill, interval) for kill in swallowed.kills}
    normalDeaths = {kill["name"]: Death(normal, kill, interval) for kill in normal.kills}

    # The setup: what each victim holds or where it stands when it dies, in both games.
    for name, isReady, text in SETUP:
        for game, deaths in (("swallowed", swallowedDeaths), ("normal", normalDeaths)):
            death = deaths.get(name)
            ready = death is not None and death.victim is not None and isReady(death.victim, death.held)
            checks.check(ready, f"{game}: {name} {text}")

    # Swallowed: every victim and what it held gone, nothing new near it, its own sound.
    for name, death in swallowedDeaths.items():
        checks.check(not death.stays and not death.heldLeft,
                     f"swallowed: {name} and the {len(death.held)} it held are gone")
        checks.check(not death.remains, f"swallowed: {name} leaves no remains ({', '.join(death.remains) or 'none'})")
    for frame in sorted({death.frame for death in swallowedDeaths.values()}):
        dying = [death for death in swallowedDeaths.values() if death.frame == frame]
        voices = sum(SWALLOWED_SOUNDS[death.name][1] for death in dying
                     if SWALLOWED_SOUNDS[death.name][0] == INFANTRY_VOICE)
        voices += sum(len(death.held) for death in dying if death.name == "SwHumvee")
        crunches = sum(1 for death in dying if SWALLOWED_SOUNDS[death.name][0] == VEHICLE_CRUNCH)
        checks.check(swallowed.soundsAt(frame, INFANTRY_VOICE) == voices,
                     f"swallowed: frame {frame}: {voices} infantry say {INFANTRY_VOICE} "
                     f"({swallowed.soundsAt(frame, INFANTRY_VOICE)})")
        checks.check(swallowed.soundsAt(frame, VEHICLE_CRUNCH) == crunches,
                     f"swallowed: frame {frame}: {crunches} vehicles play {VEHICLE_CRUNCH} "
                     f"({swallowed.soundsAt(frame, VEHICLE_CRUNCH)})")

    # Normal: each killed unit leaves what it left before (its slow death or new objects at it), and no crunch.
    for name, death in normalDeaths.items():
        checks.check(death.stays or bool(death.remains), f"normal: {name} leaves remains "
                     f"({'its slow death' if death.stays else ', '.join(death.remains) or 'nothing'})")
    crunches = sum(1 for sound in normal.audio if sound["event"] == VEHICLE_CRUNCH)
    checks.check(crunches == 0, f"normal: no {VEHICLE_CRUNCH} ({crunches})")

    # The content test: every infantry, vehicle and portable structure the game knows has its DestroyDie, every vehicle
    # its crunch.
    summary = swallowed.swallowSummary
    checks.check(summary is not None and int(summary["templates"]) > 0, "content: the templates were checked")
    if summary is not None:
        withoutRemoval = [values["template"] for values in swallowed.swallowModules if values["removes_body"] == "no"]
        silentVehicles = [values["template"] for values in swallowed.swallowModules
                          if values["kind"] == "vehicle" and values["plays_sound"] == "no"]
        silentInfantry = [values["template"] for values in swallowed.swallowModules
                          if values["kind"] == "infantry" and values["plays_sound"] == "no"]
        checks.check(not withoutRemoval, f"content: {summary['templates']} infantry, vehicles and portable structures "
                     f"have a DestroyDie for SWALLOWED (without: {', '.join(withoutRemoval) or 'none'})")
        checks.check(not silentVehicles,
                     f"content: every vehicle plays the crunch (without: {', '.join(silentVehicles) or 'none'})")
        print(f"INFO infantry without a death voice, no sound: {', '.join(silentInfantry) or 'none'}")
    return checks.failed


if __name__ == "__main__":
    sys.exit(main())
