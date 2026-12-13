#!/usr/bin/env python3
"""Tests of the END bot pool (end_bot_pool.py) with a fake game: run-end-bot.sh that prints the game's lines.

The fake game prints "LAN_TEST hosting" at once, "LAN_TEST map name=" (the game started) once the file "start"
is in its user data folder, and ends once "end" is there (and removes both: the account hosts again); "fail" makes it end at once with exit 1, "nosignin"
with the game's no-sign-in error.

  python3 -I scripts/server/bot-pool/test_end_bot_pool.py
"""
import json
import os
import shutil
import sys
import tempfile
import time
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import end_bot_pool  # noqa: E402

FAKE_GAME = r"""#!/bin/sh
# The fake game: its arguments as the pool gives them, its folder from -userDataDir.
while [ $# -gt 0 ]; do
    case "$1" in
        -userDataDir) data="$2"; shift ;;
        -botRoom) room="$2"; shift ;;
    esac
    shift
done
echo "BUILD ${FAKE_BUILD}"
if [ -f "$data/nosignin" ]; then echo "LAN_TEST error: no stored sign-in the server takes"; exit 1; fi
if [ -f "$data/fail" ]; then echo "LAN_TEST error: broken"; exit 1; fi
echo "LAN_TEST hosting map='x' room=$room"
while [ ! -f "$data/start" ]; do sleep 0.05; done
echo "LAN_TEST map name='x'"
while [ ! -f "$data/end" ]; do sleep 0.05; done
rm -f "$data/start" "$data/end"
echo "LAN_TEST ok"
"""


class PoolTest(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp(prefix="end-bot-pool-test-")
        self.accounts = os.path.join(self.root, "accounts")
        os.makedirs(self.accounts)
        self.make_runtime("build-1")
        os.symlink(os.path.join(self.root, "build-1"), os.path.join(self.root, "current"))
        self.pools = []

    def tearDown(self):
        for pool in self.pools:
            pool.stop_all()
        shutil.rmtree(self.root, ignore_errors=True)

    def make_runtime(self, name):
        folder = os.path.join(self.root, name)
        os.makedirs(folder)
        script = os.path.join(folder, "run-end-bot.sh")
        with open(script, "w") as file:
            file.write(FAKE_GAME.replace("${FAKE_BUILD}", name))
        os.chmod(script, 0o755)

    def add_accounts(self, count):
        for index in range(count):
            folder = os.path.join(self.accounts, "bot%02d" % (index + 1))
            os.makedirs(folder, exist_ok=True)
            with open(os.path.join(folder, end_bot_pool.SIGN_IN_FILE), "w") as file:
                file.write("{}")

    def make_pool(self, rooms, max_games, clock=time.time, **more):
        settings = {"runtime": os.path.join(self.root, "current"), "zero_hour_data": self.root, "generals_data": self.root,
                    "accounts": self.accounts, "logs": os.path.join(self.root, "logs"), "rooms": rooms,
                    "max_games": max_games, "nice": 0}
        settings.update(more)
        path = os.path.join(self.root, "pool.json")
        with open(path, "w") as file:
            json.dump(settings, file)
        pool = end_bot_pool.BotPool(path, clock=clock)
        self.pools.append(pool)
        return pool

    def touch(self, account, name):
        with open(os.path.join(self.accounts, account, name), "w"):
            pass

    def run_until(self, pool, condition, seconds=10):
        deadline = time.time() + seconds
        while time.time() < deadline:
            status = pool.step()
            if condition(status):
                return status
            time.sleep(0.05)
        self.fail("not reached in %d s: %s" % (seconds, json.dumps(pool.step(), indent=1)))

    @staticmethod
    def states(status):
        return sorted((process["room"], process["state"]) for process in status["processes"])

    def test_one_open_room_per_kind(self):
        self.add_accounts(4)
        pool = self.make_pool(["1v1-hard", "2v2-medium", "ffa-easy"], 6)
        status = self.run_until(pool, lambda status: [p["state"] for p in status["processes"]].count("open") == 3)
        self.assertEqual(self.states(status), [("1v1-hard", "open"), ("2v2-medium", "open"), ("ffa-easy", "open")])
        # Steady: no more processes.
        for _ in range(5):
            status = pool.step()
        self.assertEqual(len(status["processes"]), 3)

    def test_a_started_game_gets_a_new_open_room(self):
        self.add_accounts(3)
        pool = self.make_pool(["1v1-hard"], 6)
        status = self.run_until(pool, lambda status: any(p["state"] == "open" for p in status["processes"]))
        first = status["processes"][0]["account"]
        self.touch(first, "start")
        status = self.run_until(pool, lambda status: self.states(status) == [("1v1-hard", "game"), ("1v1-hard", "open")])
        self.assertEqual(status["games_started"], 1)
        # The game ends: the room that opened meanwhile stays the only one.
        self.touch(first, "end")
        status = self.run_until(pool, lambda status: self.states(status) == [("1v1-hard", "open")])
        self.assertEqual(status["games_finished"], 1)
        self.assertNotEqual(status["processes"][0]["account"], first)

    def test_at_the_cap_the_open_rooms_close_and_open_again_after_a_game(self):
        self.add_accounts(4)
        pool = self.make_pool(["1v1-hard", "1v1-easy"], 1)
        status = self.run_until(pool, lambda status: [p["state"] for p in status["processes"]].count("open") == 2)
        hard = next(p["account"] for p in status["processes"] if p["room"] == "1v1-hard")
        self.touch(hard, "start")
        status = self.run_until(pool, lambda status: self.states(status) == [("1v1-hard", "game")])
        self.assertTrue(status["at_cap"])
        self.touch(hard, "end")
        status = self.run_until(pool, lambda status: self.states(status) == [("1v1-easy", "open"), ("1v1-hard", "open")])
        self.assertFalse(status["at_cap"])

    def test_no_free_account_no_room(self):
        self.add_accounts(1)
        pool = self.make_pool(["1v1-hard", "1v1-easy"], 6)
        status = self.run_until(pool, lambda status: any(p["state"] == "open" for p in status["processes"]))
        for _ in range(5):
            status = pool.step()
        self.assertEqual(len(status["processes"]), 1)

    def test_an_account_that_fails_at_once_rests(self):
        self.add_accounts(2)
        self.touch("bot01", "fail")
        pool = self.make_pool(["1v1-hard"], 6)
        status = self.run_until(pool, lambda status: "bot01" in status["resting_accounts"]
                                and any(p["state"] == "open" and p["account"] == "bot02" for p in status["processes"]), seconds=20)
        self.assertEqual(status["resting_accounts"], ["bot01"])

    def test_an_account_without_sign_in_rests_until_its_file_changes(self):
        self.add_accounts(1)
        self.touch("bot01", "nosignin")
        pool = self.make_pool(["1v1-hard"], 6)
        self.run_until(pool, lambda status: status["resting_accounts"] == ["bot01"] and not status["processes"])
        os.remove(os.path.join(self.accounts, "bot01", "nosignin"))
        sign_in = os.path.join(self.accounts, "bot01", end_bot_pool.SIGN_IN_FILE)
        stat = os.stat(sign_in)
        os.utime(sign_in, (stat.st_atime, stat.st_mtime + 5))
        self.run_until(pool, lambda status: any(p["state"] == "open" for p in status["processes"]))

    def test_a_new_build_replaces_open_rooms_but_not_games(self):
        self.add_accounts(4)
        pool = self.make_pool(["1v1-hard", "ffa-hard"], 6)
        status = self.run_until(pool, lambda status: [p["state"] for p in status["processes"]].count("open") == 2)
        playing = next(p["account"] for p in status["processes"] if p["room"] == "ffa-hard")
        self.touch(playing, "start")
        self.run_until(pool, lambda status: any(p["state"] == "game" for p in status["processes"]))
        self.make_runtime("build-2")
        current = os.path.join(self.root, "current")
        os.remove(current)
        os.symlink(os.path.join(self.root, "build-2"), current)
        status = self.run_until(pool, lambda status: sorted((p["room"], p["state"], p["build"]) for p in status["processes"])
                                == [("1v1-hard", "open", "build-2"), ("ffa-hard", "game", "build-1"), ("ffa-hard", "open", "build-2")])
        self.touch(playing, "end")

    def test_an_old_open_room_opens_again(self):
        self.add_accounts(2)
        offset = [0.0]
        pool = self.make_pool(["1v1-hard"], 6, clock=lambda: time.time() + offset[0])
        status = self.run_until(pool, lambda status: any(p["state"] == "open" for p in status["processes"]))
        first = status["processes"][0]["account"]
        offset[0] = 7 * 3600.0
        self.run_until(pool, lambda status: [(p["account"], p["state"]) for p in status["processes"]] == [("bot02", "open")])
        self.assertEqual(first, "bot01")

    def test_a_game_longer_than_game_max_hours_is_ended(self):
        # The backstop: a game nobody ends (the fake game plays until "end", which never comes) is stopped by the
        # pool after game_max_hours (default 3), and its slot counts free again.
        self.add_accounts(3)
        offset = [0.0]
        pool = self.make_pool(["1v1-hard"], 1, clock=lambda: time.time() + offset[0])
        self.assertEqual(pool.settings.game_max_hours, 3)
        status = self.run_until(pool, lambda status: any(p["state"] == "open" for p in status["processes"]))
        playing = status["processes"][0]["account"]
        self.touch(playing, "start")
        status = self.run_until(pool, lambda status: self.states(status) == [("1v1-hard", "game")])
        self.assertTrue(status["at_cap"])
        # The fake game read it; gone, so the room that opens later waits for a person.
        os.remove(os.path.join(self.accounts, playing, "start"))
        # Two hours in: still playing.
        offset[0] = 2 * 3600.0
        for _ in range(5):
            status = pool.step()
        self.assertEqual(self.states(status), [("1v1-hard", "game")])
        self.assertEqual(status["games_ended_at_limit"], 0)
        # Past three hours: the game is ended, a room opens again.
        offset[0] = 3 * 3600.0 + 60
        status = self.run_until(pool, lambda status: self.states(status) == [("1v1-hard", "open")])
        self.assertEqual(status["games_ended_at_limit"], 1)
        self.assertEqual(status["games_finished"], 1)
        self.assertFalse(status["at_cap"])

    def test_game_max_hours_zero_is_no_limit(self):
        self.add_accounts(2)
        offset = [0.0]
        pool = self.make_pool(["1v1-hard"], 1, clock=lambda: time.time() + offset[0], game_max_hours=0)
        status = self.run_until(pool, lambda status: any(p["state"] == "open" for p in status["processes"]))
        playing = status["processes"][0]["account"]
        self.touch(playing, "start")
        self.run_until(pool, lambda status: self.states(status) == [("1v1-hard", "game")])
        offset[0] = 100 * 3600.0
        for _ in range(5):
            status = pool.step()
        self.assertEqual(self.states(status), [("1v1-hard", "game")])
        self.assertEqual(status["games_ended_at_limit"], 0)
        self.touch(playing, "end")

    def test_settings_refuse_unknown_rooms(self):
        self.add_accounts(1)
        with self.assertRaises(ValueError):
            self.make_pool(["1v1-brutal"], 6)
        with self.assertRaises(ValueError):
            self.make_pool(["3v3-hard"], 6)

    def test_the_command(self):
        self.add_accounts(1)
        pool = self.make_pool(["2v2-medium"], 6)
        command = pool.command("2v2-medium", "bot01", "/runtime")
        self.assertEqual(command[:4], ["nice", "-n", "0", "/runtime/run-end-bot.sh"])
        self.assertIn("-headless", command)
        self.assertIn("-noaudio", command)
        self.assertEqual(command[command.index("-botRoom") + 1], "2v2-medium")
        self.assertEqual(command[command.index("-userDataDir") + 1], os.path.join(self.accounts, "bot01"))


if __name__ == "__main__":
    unittest.main()
