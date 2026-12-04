#!/usr/bin/env python3
"""Compare the CRCs of a replay that starts from a save with the CRCs of the original game.

    compare_save_start_crcs.py <original.crc> <from-save.crc> <save frame>

Both files hold the "frame crc" lines the replay runners write (run-replay-tests-*.sh/.ps1). The
replay that starts from the save (Tests/replays/save-start-replays.json) continues the original
game at <save frame>: every CRC it compared must be the original's CRC of the same frame, and it
must have compared every CRC the original compared after the save. Prints one line; exit code 0
when they agree.
"""
import sys


def read_crcs(path):
    crcs = {}
    with open(path, encoding="ascii") as lines:
        for line in lines:
            fields = line.split()
            if len(fields) == 2:
                crcs[int(fields[0])] = fields[1]
    return crcs


def main(argv):
    if len(argv) != 4:
        sys.stderr.write(__doc__)
        return 2
    original = read_crcs(argv[1])
    from_save = read_crcs(argv[2])
    save_frame = int(argv[3])
    after_save = {frame: crc for frame, crc in original.items() if frame > save_frame}
    if not after_save:
        print("the original compared no CRC after frame %d" % save_frame)
        return 1
    for frame in sorted(from_save):
        if original.get(frame) != from_save[frame]:
            print("frame %d: %s after the save, %s in the original" % (frame, from_save[frame], original.get(frame, "none")))
            return 1
    missing = sorted(frame for frame in after_save if frame not in from_save)
    if missing:
        print("%d CRCs of the original after frame %d were not compared (first: frame %d)" % (len(missing), save_frame, missing[0]))
        return 1
    print("%d CRCs after frame %d equal to the original's" % (len(after_save), save_frame))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
