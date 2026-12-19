#!/usr/bin/env python3
"""Compare the two runs of the update order test (run-update-order-test-macos.sh, run-update-order-test-windows.ps1).

    compare_runs.py <Alone.log> <AfterShellMap.log> <frames>

The test map played alone and after the shell map: every frame's update order (TEST_MAP update_order,
GameLogic::getUpdateOrderCRC) and logic CRC (TEST_MAP frame_crc) must be the same. Prints a PASS/FAIL line per check;
exit code: the failed checks.
"""
import sys


def read(path):
    with open(path, errors="replace") as log:
        lines = log.read().splitlines()
    order = [line for line in lines if line.startswith("TEST_MAP update_order ")]
    crcs = [line for line in lines if line.startswith("TEST_MAP frame_crc ")]
    return lines, order, crcs


def first_difference(first, second):
    for one, other in zip(first, second):
        if one != other:
            return "first difference: %s / %s" % (one, other)
    return "%d / %d lines" % (len(first), len(second))


def main(argv):
    if len(argv) != 4:
        sys.stderr.write(__doc__)
        return 100
    frames = int(argv[3])
    alone, alone_order, alone_crcs = read(argv[1])
    after, after_order, after_crcs = read(argv[2])
    failed = 0

    def check(description, ok, detail=""):
        nonlocal failed
        print(("PASS  " if ok else "FAIL  ") + description)
        if not ok:
            failed += 1
            if detail:
                print("      " + detail)

    done = "TEST_MAP ok frames=%d " % frames
    check("the map ran alone", any(line.startswith(done) for line in alone))
    check("the shell map was played first", any(line.startswith("TEST_MAP first_map ") for line in after))
    check("the map ran after the shell map", any(line.startswith(done) for line in after))
    check("the map's own objects (its map.ini) are in the game",
          any(line.startswith("TEST_MAP object_crc ") and "template=EndShip" in line for line in alone))
    check("every frame's update order is the same after the shell map",
          len(alone_order) >= frames - 2 and alone_order == after_order, first_difference(alone_order, after_order))
    check("every frame's logic CRC is the same after the shell map",
          len(alone_crcs) >= frames - 2 and alone_crcs == after_crcs, first_difference(alone_crcs, after_crcs))
    print("failed checks: %d" % failed)
    return failed


if __name__ == "__main__":
    sys.exit(main(sys.argv))
