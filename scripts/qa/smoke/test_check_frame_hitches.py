#!/usr/bin/env python3
"""Tests of check_frame_hitches.py: python3 -I scripts/qa/smoke/test_check_frame_hitches.py"""

import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_frame_hitches  # noqa: E402

START = "2026-12-07 16:42:03.599 t=0.000 start threshold=100ms\n"
END = "2026-12-07 16:44:03.599 t=120.000 summary run frames=3600 hitches=0 longest_ms=12.0\n"


def hitch(seconds, frame, milliseconds=180.0, where="game"):
    return (f"2026-12-07 16:42:03.599 t={seconds:.3f} hitch frame={frame} ms={milliseconds:.1f} since_last=1.00s "
            f"{where} | OnlineServices={milliseconds - 1:.1f} TheGameLogic=1.0\n")


class CheckFrameHitchesTest(unittest.TestCase):
    def run_check(self, text, *arguments):
        with tempfile.NamedTemporaryFile("w", suffix=".log", delete=False) as file:
            file.write(text)
        try:
            return check_frame_hitches.main([file.name, *arguments])
        finally:
            os.unlink(file.name)

    def test_a_clean_run_passes(self):
        self.assertEqual(self.run_check(START + END), 0)

    def test_loading_and_shell_hitches_do_not_count(self):
        text = START + hitch(0.1, 2, 900.0) + hitch(0.5, 40) + hitch(30.0, 900, where="shell") + END
        self.assertEqual(self.run_check(text), 0)

    def test_a_stall_every_twelve_seconds_fails(self):
        text = START + "".join(hitch(12.0 * index, 360 * index) for index in range(1, 10)) + END
        self.assertEqual(self.run_check(text), 1)

    def test_one_or_two_stray_hitches_pass(self):
        self.assertEqual(self.run_check(START + hitch(40.0, 1200) + hitch(80.0, 2400) + END), 0)
        self.assertEqual(self.run_check(START + hitch(40.0, 1200) + END, "--max-hitches", "0"), 1)

    def test_an_unfinished_run_fails(self):
        self.assertEqual(self.run_check(START), 1)

    def test_a_missing_log_is_bad_input(self):
        self.assertEqual(check_frame_hitches.main(["/nonexistent/FrameHitches.log"]), 2)


if __name__ == "__main__":
    unittest.main()
