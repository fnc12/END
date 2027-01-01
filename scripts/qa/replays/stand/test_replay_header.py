"""replay_header.py reads which build recorded a replay, its map, players and length (the replay stand plays a
replay with the build of that commit).

    python3 -I scripts/qa/replays/stand/test_replay_header.py
"""
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import replay_header  # noqa: E402

PROJECT_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "..", ".."))
OPTIONS = "US=1;M=81userdata/maps/corridors;MC=4C51A1F2;MS=2;SD=12345;C=100;SR=0;SC=10000;O=N;" \
          "S=Hfnc12,0,0,TT,5,10,0,-1,0,1,0:CH,2,10,1,-1:X:X:X:X:X:X:;"


def wide(text, size=2):
    return b"".join(ord(character).to_bytes(size, "little") for character in text + "\0")


def replay(tag=b"GENREP", build="Dec 30 2026 16:56:29 END 0.1.6 (ac946695b)", frames=26639, wide_size=2,
           options=OPTIONS, local="0"):
    data = tag + struct.pack("<iiI", 1767100000, 1767101000, frames) + bytes([0, 1]) + bytes([0, 0, 1, 0, 0, 0, 0, 0])
    data += wide("Last Replay", wide_size)
    data += struct.pack("<8H", 2026, 12, 2, 30, 21, 4, 57, 0)
    data += wide("Version 1.04", wide_size) + wide(build, wide_size)
    data += struct.pack("<III", 0x10004, 0xDEADBEEF, 0x1234)
    data += options.encode("ascii") + b"\0" + local.encode("ascii") + b"\0"
    return data + b"\x01\x02\x03"


class ReadHeader(unittest.TestCase):
    def test_an_end_replay_names_its_version_commit_map_players_and_length(self):
        header = replay_header.read_header(replay())
        self.assertEqual(header["start"], "newGame")
        self.assertEqual(header["endVersion"], "0.1.6")
        self.assertEqual(header["commit"], "ac946695b")
        self.assertFalse(header["uncommittedChanges"])
        self.assertEqual(header["map"], "81userdata/maps/corridors")
        self.assertEqual(header["seed"], "12345")
        self.assertEqual(header["frameCount"], 26639)
        self.assertEqual(header["durationSeconds"], 887)
        self.assertEqual(header["recordedAt"], "2026-12-30 21:04:57")
        self.assertEqual(header["exeCRC"], "DEADBEEF")
        self.assertTrue(header["quitEarly"])
        self.assertFalse(header["desyncGame"])
        self.assertEqual(header["disconnectedSlots"], [2])
        self.assertEqual(header["localSlot"], 0)
        self.assertEqual(header["slots"][0], {"slot": 0, "kind": "human", "name": "fnc12", "color": 5, "faction": 10,
                                              "start": 0, "team": -1})
        self.assertEqual(header["slots"][1], {"slot": 1, "kind": "computer", "name": "hard", "color": 2, "faction": 10,
                                              "start": 1, "team": -1})
        self.assertEqual([slot["kind"] for slot in header["slots"][2:]], ["closed"] * 6)

    def test_the_start_of_the_replay_comes_from_its_tag(self):
        self.assertEqual(replay_header.read_header(replay(tag=b"GENSAV"))["start"], "saveGame")
        self.assertEqual(replay_header.read_header(replay(tag=b"GENMAP"))["start"], "newGameWithMap")

    def test_a_tilde_marks_a_build_with_uncommitted_changes(self):
        header = replay_header.read_header(replay(build="  END 0.1.0 (~46bf5c1bb)"))
        self.assertEqual(header["commit"], "46bf5c1bb")
        self.assertTrue(header["uncommittedChanges"])

    def test_a_replay_of_a_build_without_a_commit_has_none(self):
        header = replay_header.read_header(replay(build="Oct 17 2005 17:31:25"))
        self.assertIsNone(header["commit"])
        self.assertIsNone(header["endVersion"])

    def test_old_macos_replays_with_four_byte_wide_chars_are_read(self):
        header = replay_header.read_header(replay(wide_size=4))
        self.assertEqual(header["wideCharBytes"], 4)
        self.assertEqual(header["replayName"], "Last Replay")
        self.assertEqual(header["commit"], "ac946695b")

    def test_a_file_that_is_not_a_replay_is_refused(self):
        with self.assertRaises(replay_header.ReplayHeaderError):
            replay_header.read_header(b"GENSAV" + bytes(200))
        with self.assertRaises(replay_header.ReplayHeaderError):
            replay_header.read_header(b"XXXXXX" + bytes(100))

    def test_a_header_without_game_options_is_refused(self):
        with self.assertRaises(replay_header.ReplayHeaderError):
            replay_header.read_header(replay(options="garbage"))

    def test_a_cut_header_is_refused(self):
        with self.assertRaises(replay_header.ReplayHeaderError):
            replay_header.read_header(replay()[:60])

    def test_the_test_replay_of_a_game_from_a_save_is_read(self):
        path = os.path.join(PROJECT_ROOT, "Tests", "replays", "macos", "macos_2p_pripyat_gui_save_start.rep")
        header = replay_header.read_header_file(path)
        self.assertEqual(header["start"], "saveGame")
        self.assertEqual(header["commit"], "7e8e17091")
        self.assertEqual(header["map"], "81maps/pripyat v3")


if __name__ == "__main__":
    unittest.main()
