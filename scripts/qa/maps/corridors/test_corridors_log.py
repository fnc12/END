#!/usr/bin/env python3
"""corridors_log.py's commands on a replay's trace: python3 -I scripts/qa/maps/corridors/test_corridors_log.py

The trace is a small SQLite file made here with the tables of the engine's -replayTrace the commands read.
"""
import os
import sqlite3
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import corridors_log  # noqa: E402


def make_trace(directory, ranks):
    path = os.path.join(directory, "trace.sqlite")
    database = sqlite3.connect(path)
    database.execute("create table meta (key text not null, value text not null, primary key(key))")
    database.execute("create table players (player_index integer not null, name text not null, primary key(player_index))")
    database.execute("create table ranks (sequence integer not null, frame integer not null, player_index integer not null, "
                     "rank_level integer not null, primary key(sequence))")
    database.execute("insert into meta values ('frames_per_second', '30')")
    database.executemany("insert into players values (?, ?)", [(2, "fnc12"), (3, "Medium Army")])
    database.executemany("insert into ranks values (?, ?, ?, ?)", ranks)
    database.commit()
    database.close()
    return path


class LevelsTest(unittest.TestCase):
    def test_the_players_levels_in_game_time(self):
        # The owner's corridors replay of 30.12.2026: the AI's levels in between are not his.
        with tempfile.TemporaryDirectory() as directory:
            trace = make_trace(directory, [(228, 4483, 3, 5), (3403, 7686, 2, 3), (4220, 8506, 2, 4),
                                           (5951, 10511, 2, 6), (16982, 21401, 2, 10)])
            self.assertEqual(corridors_log.levels(trace, "fnc12"), "3@4:16 4@4:43 6@5:50 10@11:53")

    def test_none_without_a_level_gained(self):
        with tempfile.TemporaryDirectory() as directory:
            trace = make_trace(directory, [(228, 4483, 3, 5)])
            self.assertEqual(corridors_log.levels(trace, "fnc12"), "none")


if __name__ == "__main__":
    unittest.main()
