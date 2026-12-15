#!/usr/bin/env python3
"""The dance scene's scripts (a list for add_map_scripts.py): dancers in rows behind a lead, the dance on cue, the camera.

    build_dance_scene.py <out scripts.json> [--center x,y] [--facing radians] [--start seconds] [--rows spec]

The dancers are map.ini's EndDancer* objects (this folder). The lead (EndDancerBurton, named Lead) stands at --center
and faces --facing (the direction the camera looks from); the rows stand behind him, each "type:count" in --rows
(default 3 rows: Rangers, civilians, Rangers). Every dancer is spawned in the first frame, standing; at --start seconds
one script sets USER_1 on all of them (NAMED_SET_MODEL_CONDITION), so they start the clip in the same frame and dance
in step. The camera follows the lead and moves on timers: close on the lead, out over the rows, a quarter turn, in again.
"""
import argparse
import json
import math

ROW_GAP = 26.0  # between rows
SIDE_GAP = 18.0  # between dancers of a row


def spawn(name, object_type, x, y, angle):
    return {"type": "UNIT_SPAWN_NAMED_LOCATION_ORIENTATION",
            "params": [["UNIT", name], ["OBJECT_TYPE", object_type], ["TEAM", "teamplayer0"], ["COORD3D", [x, y, 0]],
                       ["ANGLE", angle]]}


def timer(name, seconds):
    return {"type": "SET_MILLISECOND_TIMER", "params": [["COUNTER", name], ["REAL", seconds]]}


def on_timer(name, actions):
    return {"name": name, "oneShot": True,
            "conditions": [[{"type": "TIMER_EXPIRED", "params": [["COUNTER", name]]}]], "actions": actions}


def camera(kind, *values):
    return {"type": kind, "params": [["REAL", float(v)] for v in values]}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("out")
    parser.add_argument("--center", default="1000,900")
    parser.add_argument("--facing", type=float, default=-math.pi / 2)
    parser.add_argument("--start", type=float, default=1.0)
    parser.add_argument("--rows", default="EndDancerRanger:3,EndDancerMan:2+EndDancerWoman:1,EndDancerRanger:4,EndDancerMan:1+EndDancerWoman:2,EndDancerRanger:5")
    args = parser.parse_args()

    cx, cy = (float(v) for v in args.center.split(","))
    # Behind the lead is away from where he faces; a row runs across that.
    back = (-math.cos(args.facing), -math.sin(args.facing))
    side = (-back[1], back[0])
    dancers = [("Lead", "EndDancerBurton", cx, cy)]
    for row_index, row in enumerate(args.rows.split(",")):
        types = []
        for group in row.split("+"):
            object_type, count = group.split(":")
            types += [object_type] * int(count)
        # Mix the groups of a row: alternate them from both ends.
        mixed = []
        while types:
            mixed.append(types.pop(0))
            if types:
                mixed.append(types.pop())
        distance = ROW_GAP * (row_index + 1)
        offset = (row_index % 2) * SIDE_GAP / 2  # every other row shifted half a place, as the video's rows
        for i, object_type in enumerate(mixed):
            across = (i - (len(mixed) - 1) / 2) * SIDE_GAP + offset
            x = cx + back[0] * distance + side[0] * across
            y = cy + back[1] * distance + side[1] * across
            dancers.append(("Row%dDancer%d" % (row_index + 1, i + 1), object_type, round(x, 1), round(y, 1)))

    # Letterbox mode hides the control bar, so the world fills the screen (the bars are drawn over it later).
    setup = [{"type": "MAP_REVEAL_ALL_PERM", "params": [["SIDE", "player0"]]}, {"type": "CAMERA_LETTERBOX_BEGIN"}]
    setup += [spawn(name, object_type, x, y, args.facing) for name, object_type, x, y in dancers]
    setup += [{"type": "CAMERA_FOLLOW_NAMED", "params": [["UNIT", "Lead"], ["BOOLEAN", 1]]},
              camera("ZOOM_CAMERA", 0.35, 0.0, 0.0, 0.0),
              camera("PITCH_CAMERA", 0.8, 0.0, 0.0, 0.0),
              timer("Dance", args.start),
              timer("CameraOut", args.start + 1.0),
              timer("CameraTurn", args.start + 9.0),
              timer("CameraIn", args.start + 17.0)]
    scripts = [{"name": "Dance scene setup", "oneShot": True, "conditions": [[{"type": "CONDITION_TRUE"}]],
                "actions": setup},
               on_timer("Dance", [{"type": "NAMED_SET_MODEL_CONDITION",
                                   "params": [["UNIT", name], ["TEXT_STRING", "USER_1"], ["BOOLEAN", 1]]}
                                  for name, object_type, x, y in dancers]),
               on_timer("CameraOut", [camera("ZOOM_CAMERA", 0.6, 7.0, 2.0, 2.0)]),
               on_timer("CameraTurn", [camera("ROTATE_CAMERA", 0.125, 8.0, 2.0, 2.0)]),
               on_timer("CameraIn", [camera("ZOOM_CAMERA", 0.4, 6.0, 2.0, 2.0)])]
    json.dump(scripts, open(args.out, "w"), indent=1)
    print(len(dancers), "dancers")


if __name__ == "__main__":
    main()
