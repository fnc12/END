"""replay_stand.py: the owner's replays are kept once per file, each with where it was found; a headless run is
judged by its compared CRCs (a mismatch is a desync); maps are staged with lower case paths; a build carries the
EndMaps.big of its commit; a failed build is remembered only when the commit broke it; the report names the build and
the frame of a desync.

    python3 -I scripts/qa/replays/stand/test_replay_stand.py
"""
import contextlib
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import replay_stand  # noqa: E402
from test_replay_header import replay  # noqa: E402
build_big = replay_stand.build_big

MATCH = "[GeneralsX] REPLAY_CRC_COMPARE frame={} inGame=0x0000ABCD replay=0x0000ABCD match\n"
MISMATCH = "[GeneralsX] REPLAY_CRC_COMPARE frame={} inGame=0x00001111 replay=0x00002222 MISMATCH\n"


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb" if isinstance(data, bytes) else "w", **({} if isinstance(data, bytes) else {"encoding": "utf-8"})) as stream:
        stream.write(data)


def make_stand(root):
    config = {"machines": {"pc": {"kind": "windows", "ssh": "pc", "outbox": "D:/ci/replay-stand/outbox"},
                           "mac": {"kind": "macos", "ssh": "mac", "userData": "Library/GeneralsZH"}}}
    write(os.path.join(root, "stand.json"), json.dumps(config))
    return replay_stand.Stand.open(root)


class ParseGameLog(unittest.TestCase):
    def test_every_crc_equal_is_a_pass(self):
        text = MATCH.format(100) + MATCH.format(200) + "Elapsed Time: 00:05 Game Time: 01:10/01:10\n"
        result = replay_stand.parse_game_log(text, 0, False)
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["compares"], 2)
        self.assertEqual(result["lastComparedFrame"], 200)
        self.assertEqual(result["reachedSeconds"], 70)

    def test_a_mismatch_is_a_desync_with_its_frame_and_the_last_equal_frame(self):
        text = MATCH.format(100) + MATCH.format(200) + MISMATCH.format(18300)
        result = replay_stand.parse_game_log(text, 1, False)
        self.assertEqual(result["status"], "desync")
        self.assertEqual(result["firstMismatch"], {"frame": 18300, "time": "10:10", "inGame": "00001111",
                                                   "replay": "00002222"})
        self.assertEqual(result["lastMatchFrame"], 200)

    def test_a_desync_at_the_first_compare_has_no_equal_frame(self):
        result = replay_stand.parse_game_log(MISMATCH.format(100), 1, False)
        self.assertIsNone(result["lastMatchFrame"])

    def test_exit_zero_without_a_compare_proves_nothing(self):
        text = "[GeneralsX] REPLAY_MAP the map of the replay cannot be used: 'x'\n"
        result = replay_stand.parse_game_log(text, 0, False)
        self.assertEqual(result["status"], "noCompare")
        self.assertEqual(result["notes"], ["[GeneralsX] REPLAY_MAP the map of the replay cannot be used: 'x'"])

    def test_a_crash_and_a_timeout_are_told_apart(self):
        self.assertEqual(replay_stand.parse_game_log(MATCH.format(100), 139, False)["status"], "failed")
        self.assertEqual(replay_stand.parse_game_log(MATCH.format(100), 137, True)["status"], "timeout")

    def test_a_mismatch_wins_over_a_crash(self):
        self.assertEqual(replay_stand.parse_game_log(MISMATCH.format(100), 139, False)["status"], "desync")

    def test_the_crc_file_has_frame_and_crc_per_compare(self):
        self.assertEqual(replay_stand.crc_lines(MATCH.format(100) + MISMATCH.format(200)), "100 0000ABCD\n200 00001111\n")


class Storage(unittest.TestCase):
    def test_maps_are_copied_with_lower_case_paths(self):
        with tempfile.TemporaryDirectory() as root:
            write(os.path.join(root, "in", "Corridors", "Corridors.endmap"), b"map")
            write(os.path.join(root, "in", "MapCache.ini"), b"cache")
            replay_stand.copy_lower_case(os.path.join(root, "in"), os.path.join(root, "out"))
            self.assertTrue(os.path.isfile(os.path.join(root, "out", "corridors", "corridors.endmap")))
            self.assertTrue(os.path.isfile(os.path.join(root, "out", "mapcache.ini")))

    def test_a_replay_found_twice_is_stored_once_with_both_places(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            data = replay()
            first, first_new = stand.store_replay(data, "pc", "C:/Replays", "3cors.rep", "2026-12-30T16:24:59Z")
            second, second_new = stand.store_replay(data, "pc", "C:/Replays", "00000000.rep", "2026-12-30T16:24:59Z")
            again, again_new = stand.store_replay(data, "pc", "C:/Replays", "3cors.rep", "2026-12-30T16:24:59Z")
            self.assertEqual({first, second, again}, {replay_stand.replay_id(data)})
            self.assertEqual((first_new, second_new, again_new), (True, False, False))
            info = stand.replay_info(first)
            self.assertEqual([source["name"] for source in info["sources"]], ["3cors.rep", "00000000.rep"])
            self.assertEqual(info["header"]["commit"], "ac946695b")

    def test_a_file_that_is_not_a_replay_is_kept_with_the_error(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            identifier, _ = stand.store_replay(b"nonsense", "mac", "Replays", "x.rep", "2026-12-01T00:00:00Z")
            self.assertIn("error", stand.replay_info(identifier)["header"])

    def test_the_windows_outbox_and_the_mac_folder_are_taken_in(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            pc_data = replay()
            mac_data = replay(build="  END 0.1.6 (3828c8028)")
            pc_inbox = os.path.join(root, "inbox-pc")
            pc_id = replay_stand.replay_id(pc_data)
            write(os.path.join(pc_inbox, "replays", f"{pc_id}.rep"), pc_data)
            write(os.path.join(pc_inbox, "replays", "index.tsv"),
                  f"\ufeff{pc_id}\t{len(pc_data)}\t2026-12-30T16:24:59Z\tC:\\Users\\fnc12\\OneDrive\\Документы\\Replays\t3cors.rep\r\n")
            write(os.path.join(pc_inbox, "maps", "0", "Corridors", "Corridors.endmap"), b"pc map")
            write(os.path.join(pc_inbox, "maps", "1", "Strait of Hormuz", "Strait of Hormuz.map"), b"hormuz")
            mac_inbox = os.path.join(root, "inbox-mac")
            write(os.path.join(mac_inbox, "Replays", "00000000.rep"), mac_data)
            write(os.path.join(mac_inbox, "Replays", "notes.txt"), b"not a replay")
            write(os.path.join(mac_inbox, "Maps", "Corridors", "Corridors.endmap"), b"mac map")
            self.assertEqual(stand.ingest_windows("pc", pc_inbox), [(pc_id, True)])
            self.assertEqual(stand.ingest_macos("mac", mac_inbox), [(replay_stand.replay_id(mac_data), True)])
            pc_source = stand.replay_info(pc_id)["sources"][0]
            self.assertEqual(pc_source["folder"], "C:\\Users\\fnc12\\OneDrive\\Документы\\Replays")
            self.assertEqual(pc_source["name"], "3cors.rep")
            with open(stand.path("maps", "pc", "corridors", "corridors.endmap"), "rb") as stream:
                self.assertEqual(stream.read(), b"pc map")
            self.assertTrue(os.path.isfile(stand.path("maps", "pc", "strait of hormuz", "strait of hormuz.map")))
            with open(stand.path("maps", "mac", "corridors", "corridors.endmap"), "rb") as stream:
                self.assertEqual(stream.read(), b"mac map")
            mac_source = stand.replay_info(replay_stand.replay_id(mac_data))["sources"][0]
            self.assertEqual(mac_source["folder"], "Library/GeneralsZH/Replays")

    def test_a_replay_with_a_result_is_not_pending(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            played, _ = stand.store_replay(replay(frames=1), "pc", "R", "a.rep", "2026-12-01T00:00:00Z")
            waiting, _ = stand.store_replay(replay(frames=2), "pc", "R", "b.rep", "2026-12-02T00:00:00Z")
            stand.write_result(played, {"status": "passed"})
            self.assertEqual(stand.pending_ids(), [waiting])
            self.assertEqual(stand.replay_ids(), [waiting, played])
            self.assertEqual(stand.resolve_id(waiting[:6]), waiting)

    def test_a_replay_without_a_commit_is_listed_not_played(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            identifier, _ = stand.store_replay(replay(build="Oct 17 2005 17:31:25"), "pc", "R", "q.rep", "2023-10-16T16:18:54Z")
            self.assertEqual(stand.play(identifier)["status"], "noCommit")
            self.assertEqual(stand.pending_ids(), [])


class FakeBuildStand(replay_stand.Stand):
    """A stand whose clone, git and docker are stand-ins: the build's container exits with the next code of codes
    and, when it exits 0, leaves what z_generals and build-end-maps.sh leave in the build folder."""

    def __init__(self, directory, codes, end_maps_script=True, commit="ac946695b34fe57d78a4b7b7ed1b55efddf8debd"):
        super().__init__(directory, {"gameData": {"zh": "/zh", "generals": "/generals"}})
        self.codes = list(codes)
        self.commands = []
        self.commit = commit
        if end_maps_script:
            write(self.path("src", "scripts", "release", "build-end-maps.sh"), "#!/bin/bash\n")

    def full_commit(self, commit):
        if commit == "0ff11e0ff":
            raise replay_stand.StandError("git exit 128: could not resolve host github.com")
        return self.commit if self.commit.startswith(commit) else None

    def has_end_maps_script(self, full):
        return os.path.isfile(self.path("src", replay_stand.END_MAPS_SCRIPT))

    def checkout(self, full):
        pass

    def ci_environment(self):
        return {"GENERALSX_DOCKER_IMAGE": "image", "GENERALSX_VCPKG_ROOT": "/v", "GENERALSX_VCPKG_BINARY_CACHE": "/c",
                "GENERALSX_VCPKG_DOWNLOADS": "/d"}

    def run_container(self, command, container, log_path):
        self.commands.append(command)
        code = self.codes.pop(0)
        if code == 0:
            deploy = self.path("src", "build", "linux64-deploy")
            write(os.path.join(deploy, "GeneralsMD", "END"), b"elf")
            write(os.path.join(deploy, "GeneralsMD", "generalsx.big"), b"big")
            if "build-end-maps.sh" in command[-1]:
                write(os.path.join(deploy, "EndMaps.big"), b"maps")
        return code


class Building(unittest.TestCase):
    def test_a_commit_with_build_end_maps_gets_its_end_maps_next_to_the_game(self):
        with tempfile.TemporaryDirectory() as root:
            stand = FakeBuildStand(root, [0])
            target = stand.build("ac946695b")
            self.assertEqual(target, stand.path("builds", stand.commit))
            with open(os.path.join(target, "EndMaps.big"), "rb") as stream:
                self.assertEqual(stream.read(), b"maps")
            self.assertTrue(os.path.isfile(os.path.join(target, "END")))
            command = stand.commands[0]
            self.assertIn("/zh:/data/GeneralsZH:ro", command)
            self.assertIn("scripts/release/build-end-maps.sh build/editor-cli/end-editor-cli "
                          "build/linux64-deploy/EndMaps.big", command[-1])

    def test_a_commit_without_the_script_is_built_without_end_maps(self):
        with tempfile.TemporaryDirectory() as root:
            stand = FakeBuildStand(root, [0], end_maps_script=False)
            target = stand.build("ac946695b")
            self.assertFalse(os.path.exists(os.path.join(target, "EndMaps.big")))
            self.assertNotIn("build-end-maps.sh", stand.commands[0][-1])
            self.assertNotIn("/zh:/data/GeneralsZH:ro", stand.commands[0])

    def test_a_kept_build_without_the_end_maps_its_commit_makes_is_built_again(self):
        with tempfile.TemporaryDirectory() as root:
            stand = FakeBuildStand(root, [0])
            kept = stand.path("builds", stand.commit)
            write(os.path.join(kept, "END"), b"old elf")
            identifier, _ = stand.store_replay(replay(), "pc", "R", "a.rep", "2026-12-01T00:00:00Z")
            played = []
            stand.run_replay = lambda identifier, info, build, trace: played.append(build) or {"status": "passed"}
            stand.play(identifier)
            self.assertEqual(len(stand.commands), 1)
            self.assertIn("build-end-maps.sh", stand.commands[0][-1])
            self.assertEqual(played, [kept])
            with open(os.path.join(kept, "EndMaps.big"), "rb") as stream:
                self.assertEqual(stream.read(), b"maps")
            stand.build("ac946695b")
            self.assertEqual(len(stand.commands), 1)

    def test_a_kept_build_of_a_commit_without_the_script_is_not_built_again(self):
        with tempfile.TemporaryDirectory() as root:
            stand = FakeBuildStand(root, [], end_maps_script=False)
            kept = stand.path("builds", stand.commit)
            write(os.path.join(kept, "END"), b"old elf")
            self.assertEqual(stand.build("ac946695b"), kept)
            self.assertEqual(stand.commands, [])

    def test_the_script_is_looked_up_in_the_commit_not_in_the_checked_out_tree(self):
        with tempfile.TemporaryDirectory() as root:
            stand = replay_stand.Stand(root, {})
            source = stand.path("src")
            git = ["git", "-C", source, "-c", "user.name=t", "-c", "user.email=t@t"]
            replay_stand.run(["git", "init", "-q", source])
            write(os.path.join(source, "README"), "old\n")
            replay_stand.run([*git, "add", "-A"])
            replay_stand.run([*git, "commit", "-q", "-m", "before"])
            before = replay_stand.run([*git, "rev-parse", "HEAD"]).strip()
            write(os.path.join(source, replay_stand.END_MAPS_SCRIPT), "#!/bin/bash\n")
            replay_stand.run([*git, "add", "-A"])
            replay_stand.run([*git, "commit", "-q", "-m", "maps"])
            after = replay_stand.run([*git, "rev-parse", "HEAD"]).strip()
            self.assertTrue(stand.has_end_maps_script(after))
            self.assertFalse(stand.has_end_maps_script(before))

    def test_the_last_commits_end_maps_are_removed_before_the_build(self):
        script = replay_stand.build_script(4, True)
        self.assertLess(script.index("rm -f build/linux64-deploy/EndMaps.big"), script.index("cmake --build"))

    def test_the_replay_is_played_by_the_build_folder_the_end_maps_are_in(self):
        with tempfile.TemporaryDirectory() as root:
            stand = FakeBuildStand(root, [0])
            target = stand.build("ac946695b")
            played = []
            stand.run_replay = lambda identifier, info, build, trace: played.append(build) or {"status": "passed"}
            identifier, _ = stand.store_replay(replay(), "pc", "R", "a.rep", "2026-12-01T00:00:00Z")
            stand.play(identifier)
            self.assertEqual(played, [target])

    def test_a_build_the_commit_breaks_is_remembered_and_tried_again_by_play_force(self):
        with tempfile.TemporaryDirectory() as root:
            stand = FakeBuildStand(root, [1, 0])
            identifier, _ = stand.store_replay(replay(), "pc", "R", "a.rep", "2026-12-01T00:00:00Z")
            stand.run_replay = lambda identifier, info, build, trace: {"status": "passed"}
            self.assertEqual(stand.play(identifier)["status"], "buildFailed")
            self.assertTrue(os.path.isfile(stand.path("builds", f"{stand.commit}.failed")))
            self.assertIsNone(stand.build("ac946695b"))
            self.assertEqual(len(stand.commands), 1)
            self.assertEqual(stand.play(identifier, force=True)["status"], "passed")
            self.assertFalse(os.path.exists(stand.path("builds", f"{stand.commit}.failed")))

    def test_a_build_cut_off_by_docker_or_memory_is_not_remembered(self):
        for code in (125, 137):
            with tempfile.TemporaryDirectory() as root:
                stand = FakeBuildStand(root, [code, 0])
                identifier, _ = stand.store_replay(replay(), "pc", "R", "a.rep", "2026-12-01T00:00:00Z")
                stand.run_replay = lambda identifier, info, build, trace: {"status": "passed"}
                result = stand.play(identifier)
                self.assertEqual(result["status"], "standError")
                self.assertIn(f"docker exit {code}", result["error"])
                self.assertFalse(os.path.exists(stand.path("builds", f"{stand.commit}.failed")))
                self.assertEqual(stand.pending_ids(), [identifier])
                self.assertEqual(stand.play(identifier)["status"], "passed")

    def test_a_network_failure_is_a_stand_failure_not_an_unknown_commit(self):
        with tempfile.TemporaryDirectory() as root:
            stand = FakeBuildStand(root, [])
            offline, _ = stand.store_replay(replay(build="  END 0.1.6 (0ff11e0ff)"), "pc", "R", "a.rep", "2026-12-01T00:00:00Z")
            unknown, _ = stand.store_replay(replay(build="  END 0.1.6 (deadbeef0)"), "pc", "R", "b.rep", "2026-12-02T00:00:00Z")
            result = stand.play(offline)
            self.assertEqual(result["status"], "standError")
            self.assertIn("could not resolve host", result["error"])
            self.assertEqual(stand.play(unknown)["status"], "unknownCommit")
            self.assertEqual(stand.pending_ids(), [offline])
            self.assertIn("сбой стенда", replay_stand.result_text(result))


class Maps(unittest.TestCase):
    def test_extra_maps_fill_in_what_the_machine_does_not_have(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            write(stand.path("maps", "pc", "corridors", "corridors.endmap"), b"pc map")
            write(stand.path("extra-maps", "Bay of Pigs", "Bay of Pigs.endmap"), b"bay of pigs")
            write(stand.path("extra-maps", "Corridors", "Corridors.endmap"), b"an old corridors")
            target = os.path.join(root, "user", "Maps")
            stand.stage_maps("pc", target)
            with open(os.path.join(target, "bay of pigs", "bay of pigs.endmap"), "rb") as stream:
                self.assertEqual(stream.read(), b"bay of pigs")
            with open(os.path.join(target, "corridors", "corridors.endmap"), "rb") as stream:
                self.assertEqual(stream.read(), b"pc map")

    def test_a_machine_without_maps_gets_the_extra_maps_only(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            write(stand.path("extra-maps", "Bay of Pigs", "Bay of Pigs.endmap"), b"bay of pigs")
            target = os.path.join(root, "user", "Maps")
            stand.stage_maps("mac", target)
            self.assertEqual(os.listdir(target), ["bay of pigs"])

    def test_a_missing_user_map_of_the_replay_comes_from_the_builds_end_maps(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            write(os.path.join(root, "archive", "Maps", "Straight to Hormuz", "Straight to Hormuz.endmap"), b"hormuz")
            write(os.path.join(root, "archive", "Maps", "Pripyat V3", "Pripyat V3.endmap"), b"pripyat")
            build = os.path.join(root, "build")
            os.makedirs(build)
            with contextlib.redirect_stdout(None):
                build_big.pack_big(os.path.join(root, "archive"), os.path.join(build, "EndMaps.big"))
            target = os.path.join(root, "user", "Maps")
            stand.stage_maps("pc", target, build, "81userdata/maps/straight to hormuz/straight to hormuz.map")
            with open(os.path.join(target, "straight to hormuz", "straight to hormuz.endmap"), "rb") as stream:
                self.assertEqual(stream.read(), b"hormuz")
            self.assertEqual(sorted(os.listdir(os.path.join(root, "user"))), ["Maps"])
            self.assertEqual(os.listdir(target), ["straight to hormuz"])

    def test_an_official_map_of_the_replay_is_not_copied_into_the_user_maps(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            write(os.path.join(root, "archive", "Maps", "Straight to Hormuz", "Straight to Hormuz.endmap"), b"hormuz")
            build = os.path.join(root, "build")
            os.makedirs(build)
            with contextlib.redirect_stdout(None):
                build_big.pack_big(os.path.join(root, "archive"), os.path.join(build, "EndMaps.big"))
            target = os.path.join(root, "user", "Maps")
            stand.stage_maps("pc", target, build, "81maps/straight to hormuz/straight to hormuz.map")
            self.assertEqual(os.listdir(target), [])


class Report(unittest.TestCase):
    def test_the_report_names_the_build_the_map_and_the_desync(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            synced, _ = stand.store_replay(replay(frames=1), "pc", "R", "a.rep", "2026-12-01T00:00:00Z")
            desynced, _ = stand.store_replay(replay(frames=2, tag=b"GENSAV"), "mac", "R", "b.rep", "2026-12-02T00:00:00Z")
            stand.write_result(synced, replay_stand.parse_game_log(MATCH.format(100) + MATCH.format(900), 0, False))
            stand.write_result(desynced, replay_stand.parse_game_log(MATCH.format(100) + MISMATCH.format(18300), 1, False))
            text = replay_stand.report(stand, [desynced, synced])
            self.assertIn("| mac | b.rep | 2026-12-30 21:04:57 | corridors с сейва | fnc12, ИИ hard | 0:00 | 0.1.6 (ac946695b) | "
                          "**РАССИНХРОН на 10:10 (кадр 18300, до этого сошлось до кадра 100)** |", text)
            self.assertIn("| pc | a.rep |", text)
            self.assertIn("сошлось, сравнений CRC: 2, последнее на 0:30", text)
            self.assertIn("Рассинхрон - блокер релиза: b.rep: РАССИНХРОН на 10:10", text)

    def test_a_report_without_desyncs_says_so(self):
        with tempfile.TemporaryDirectory() as root:
            stand = make_stand(root)
            identifier, _ = stand.store_replay(replay(), "pc", "R", "a.rep", "2026-12-01T00:00:00Z")
            stand.write_result(identifier, replay_stand.parse_game_log(MATCH.format(100), 0, False))
            self.assertIn("Рассинхронов нет.", replay_stand.report(stand, [identifier]))


if __name__ == "__main__":
    unittest.main()
