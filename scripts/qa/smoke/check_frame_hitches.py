#!/usr/bin/env python3
"""Check a FrameHitches.log (written by the game's -frameHitchLog, Common/FrameHitchLog.h) for stalls.

    check_frame_hitches.py <FrameHitches.log> [--after-frame N] [--max-hitches N]

The hitches of the game itself count ("game" lines, logic frame >= --after-frame, default 150: the first
seconds load models and sounds on first use). The check fails when more than --max-hitches (default 2) of them
are in the log: a periodic stall (work on a timer that blocks the main thread) gives one every few seconds. It
also fails when the log has no "summary run" line (the game did not end normally). Prints each counted hitch
and the gaps between them; exit code 0 pass, 1 fail, 2 bad input.
"""

import argparse
import re
import sys

HITCH = re.compile(r"t=(?P<t>[0-9.]+) hitch frame=(?P<frame>\d+) ms=(?P<ms>[0-9.]+) since_last=\S+ (?P<where>game|shell) \|(?P<rest>.*)$")


def parse(lines, after_frame):
    hitches = []
    finished = False
    for line in lines:
        line = line.rstrip("\n")
        if " summary run " in line:
            finished = True
        match = HITCH.search(line)
        if match and match["where"] == "game" and int(match["frame"]) >= after_frame:
            hitches.append((float(match["t"]), int(match["frame"]), float(match["ms"]), match["rest"].strip()))
    return hitches, finished


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("log")
    parser.add_argument("--after-frame", type=int, default=150)
    parser.add_argument("--max-hitches", type=int, default=2)
    arguments = parser.parse_args(argv)
    try:
        with open(arguments.log, encoding="utf-8", errors="replace") as file:
            hitches, finished = parse(file, arguments.after_frame)
    except OSError as error:
        print(f"FRAME_HITCHES error: {error}")
        return 2
    previous = None
    for seconds, frame, milliseconds, where in hitches:
        gap = "" if previous is None else f" gap={seconds - previous:.2f}s"
        print(f"FRAME_HITCHES hitch t={seconds:.3f}s frame={frame} ms={milliseconds:.1f}{gap} | {where}")
        previous = seconds
    ok = finished and len(hitches) <= arguments.max_hitches
    reason = "" if finished else " (no 'summary run' line: the game did not finish)"
    print(f"FRAME_HITCHES {'ok' if ok else 'FAIL'} hitches={len(hitches)} max={arguments.max_hitches}{reason}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
