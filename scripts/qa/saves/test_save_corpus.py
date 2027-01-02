"""save_corpus.py: the save's header, the game's log of a load and the verdict of each save.

    python3 -I scripts/qa/saves/test_save_corpus.py
"""
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import save_corpus  # noqa: E402


def ascii_string(text):
    data = text.encode("latin-1")
    return bytes([len(data)]) + data


def unicode_string(text):
    return bytes([len(text)]) + text.encode("utf-16-le")


def block(token, data):
    return ascii_string(token) + struct.pack("<i", len(data)) + data


def game_state(version=3, end_version="END 0.1.5 (ce36ccd91)", map_label="MAP:BayOfPigs", campaign=""):
    data = bytes([version])
    if version >= 2:
        data += struct.pack("<i", 0) + ascii_string("")
    data += struct.pack("<8H", 2026, 12, 16, 3, 21, 52, 0, 0)
    data += unicode_string("bay of pigs.endmap") + ascii_string(map_label) + ascii_string(campaign)
    data += struct.pack("<i", -1)
    if version >= 3:
        data += ascii_string(end_version)
    return data


def save(state=None, frame=51682):
    state = game_state() if state is None else state
    logic = bytes([13]) + struct.pack("<I", frame) + b"\0" * 8
    return (block("CHUNK_GameState", state) + block("CHUNK_Campaign", b"\x05\0") + block("CHUNK_GameLogic", logic) +
            ascii_string("SG_EOF"))


LOADED = ("TEST_MAP start map='maps\\tournament desert\\tournament desert.map' mode=skirmish\n"
          "TEST_MAP save_load frame=2 loaded_frame=25105 crc_before=9B9AF845 crc_after=C647AE63 file='Corpus.sav' "
          "end_version='END 0.1.6 (95727e5fa)'\n"
          "TEST_MAP logic_crc frame=26005 crc=080FB74E\n"
          "TEST_MAP ok frames=26005 mode=skirmish players=6 loaded_objects=146 objects=143 local_objects=1\n")
REFUSED = ("TEST_MAP start map='maps\\tournament desert\\tournament desert.map' mode=skirmish\n"
           "[SaveLoad] ERROR the block 'CHUNK_EndTriggers' of the save game 'Corpus.sav' "
           "(made by 'END 0.1.9 (abcdef012)') could not be read\n"
           "TEST_MAP error: loading the save of frame 2 failed (code 6) "
           "reason='This save was made by a newer version of END and cannot be loaded by this one.'\n")
UNREADABLE = "TEST_MAP error: the save 'Corpus.sav' cannot be read\n"


class Header(unittest.TestCase):
    def test_an_end_save_names_its_version_commit_map_and_frame(self):
        header = save_corpus.read_header(save())
        self.assertEqual(header["gameStateVersion"], 3)
        self.assertEqual(header["endVersion"], "END 0.1.5 (ce36ccd91)")
        self.assertEqual(header["commit"], "ce36ccd91")
        self.assertEqual(header["map"], "MAP:BayOfPigs")
        self.assertEqual(header["description"], "bay of pigs.endmap")
        self.assertEqual(header["frame"], 51682)
        self.assertIsNone(header["campaign"])
        self.assertIsNone(header["error"])

    def test_a_save_before_end_has_no_end_version(self):
        header = save_corpus.read_header(save(game_state(version=2, map_label="barren badlands [shw].map")))
        self.assertIsNone(header["endVersion"])
        self.assertEqual(header["map"], "barren badlands [shw].map")
        self.assertEqual(save_corpus.describe(header), "before END 0.1.0, barren badlands [shw].map, frame 51682")

    def test_a_campaign_save_names_its_campaign(self):
        header = save_corpus.read_header(save(game_state(map_label="MD_GLA02.map", campaign="gla")))
        self.assertEqual(header["campaign"], "gla")

    def test_a_newer_game_state_version_is_another_games_save(self):
        header = save_corpus.read_header(save(bytes([6]) + b"\x1e\0\0\0" * 3))
        self.assertEqual(header["gameStateVersion"], 6)
        self.assertIn("another game's save", header["error"])
        self.assertEqual(header["frame"], 51682)

    def test_a_cut_file_is_no_save(self):
        self.assertEqual(save_corpus.read_header(save()[:40])["error"], "the file ends inside a block")
        self.assertEqual(save_corpus.read_header(block("CHUNK_Other", b"") + ascii_string("SG_EOF"))["error"],
                         "no CHUNK_GameState")


class Commits(unittest.TestCase):
    def test_prefixes_of_one_commit_are_the_same(self):
        self.assertTrue(save_corpus.same_commit("ce36ccd91", "ce36ccd910f31a0843d839534926f5597f719249"))
        self.assertTrue(save_corpus.same_commit("~ce36ccd91", "ce36ccd91"))
        self.assertFalse(save_corpus.same_commit("ce36ccd91", "ce36ccd92"))
        self.assertFalse(save_corpus.same_commit("ce36", "ce36ccd91"))
        self.assertFalse(save_corpus.same_commit(None, "ce36ccd91"))


class Log(unittest.TestCase):
    def test_a_loaded_save_that_plays_on(self):
        result = save_corpus.parse_load_log(LOADED, 0, False)
        self.assertTrue(result["loaded"])
        self.assertEqual((result["loadedFrame"], result["loadCrc"]), (25105, "C647AE63"))
        self.assertEqual(result["endVersion"], "END 0.1.6 (95727e5fa)")
        self.assertEqual((result["frame"], result["crc"]), (26005, "080FB74E"))
        self.assertTrue(result["ok"])

    def test_a_refused_save_gives_the_players_message(self):
        result = save_corpus.parse_load_log(REFUSED, 1, False)
        self.assertFalse(result["loaded"])
        self.assertEqual(result["reason"],
                         "This save was made by a newer version of END and cannot be loaded by this one.")
        self.assertIn("CHUNK_EndTriggers", result["blockError"])

    def test_an_unreadable_save_has_no_message(self):
        result = save_corpus.parse_load_log(UNREADABLE, 1, False)
        self.assertEqual(result["refusal"], "the save 'Corpus.sav' cannot be read")
        self.assertIsNone(result["reason"])


class Verdict(unittest.TestCase):
    def verdict(self, text, code=0, timed_out=False, **entry):
        result = save_corpus.parse_load_log(text, code, timed_out)
        return save_corpus.verdict(dict({"expect": "load"}, **entry), result, 900)

    def test_a_save_that_loads_and_plays_on_passes(self):
        self.assertEqual(self.verdict(LOADED), (True, "загрузился, игра идёт"))

    def test_the_load_crc_of_its_own_build_must_be_the_same(self):
        self.assertTrue(self.verdict(LOADED, reference={"loadCrc": "C647AE63"})[0])
        passed, words = self.verdict(LOADED, reference={"loadCrc": "00000000"})
        self.assertFalse(passed)
        self.assertEqual(words, "CRC после загрузки C647AE63, своя сборка 00000000")

    def test_a_game_that_stops_before_the_frames_after_the_load_fails(self):
        cut = LOADED.replace("frame=26005 crc", "frame=25500 crc").replace("TEST_MAP ok", "TEST_MAP error")
        passed, words = self.verdict(cut, 1)
        self.assertFalse(passed)
        self.assertEqual(words, "загрузился, но дальше кадра 25500 не пошёл")

    def test_a_refused_end_save_fails_with_the_players_message(self):
        passed, words = self.verdict(REFUSED, 1)
        self.assertFalse(passed)
        self.assertIn("«This save was made by a newer version", words)

    def test_a_silent_refusal_and_a_hang_fail(self):
        self.assertEqual(self.verdict(UNREADABLE, 1),
                         (False,
                          "не загрузился без сообщения игроку: the save 'Corpus.sav' cannot be read"))
        self.assertEqual(self.verdict("", -9, True), (False, "не загрузился: игра зависла"))

    def test_another_games_save_passes_when_refused_with_the_players_message(self):
        passed, words = self.verdict(REFUSED, 1, expect="foreign")
        self.assertTrue(passed)
        self.assertIn("чужой формат, отказ: «This save was made by a newer version", words)

    def test_another_games_save_refused_silently_or_with_a_crash_fails(self):
        self.assertEqual(self.verdict(UNREADABLE, 1, expect="foreign"),
                         (False, "чужой формат, отказ без сообщения игроку"))
        self.assertFalse(self.verdict("", -11, expect="foreign")[0])


class CorpusFolder(unittest.TestCase):
    def test_add_copies_a_save_once_and_marks_another_games_save(self):
        with tempfile.TemporaryDirectory() as root:
            originals = os.path.join(root, "originals")
            os.makedirs(originals)
            for name, data in (("00000002.sav", save()), ("00000050.sav", save(bytes([6]) + b"\0" * 12))):
                with open(os.path.join(originals, name), "wb") as stream:
                    stream.write(data)
            corpus = save_corpus.Corpus(os.path.join(root, "corpus"))
            files = [os.path.join(originals, "00000002.sav"), os.path.join(originals, "00000050.sav")]
            corpus.add("mac", files)
            self.assertEqual(corpus.names(), ["mac-00000002", "mac-00000050"])
            self.assertEqual(corpus.entry("mac-00000002")["expect"], "load")
            self.assertEqual(corpus.entry("mac-00000050")["expect"], "foreign")
            lines = corpus.add("pc", files[:1])
            self.assertEqual(lines, [f"{files[0]}: already in the corpus as mac-00000002"])
            self.assertTrue(os.path.isfile(files[0]))

    def test_add_keeps_the_machines_user_maps_for_its_saves(self):
        with tempfile.TemporaryDirectory() as root:
            maps = os.path.join(root, "Maps", "corridors")
            os.makedirs(maps)
            with open(os.path.join(maps, "corridors.endmap"), "wb") as stream:
                stream.write(b"END map")
            original = os.path.join(root, "00000052.sav")
            with open(original, "wb") as stream:
                stream.write(save())
            corpus = save_corpus.Corpus(os.path.join(root, "corpus"))
            corpus.add("pc", [original])
            self.assertIsNone(corpus.maps(corpus.entry("pc-00000052")))
            corpus.add("pc", [original], os.path.join(root, "Maps"))
            self.assertEqual(corpus.entry("pc-00000052")["original"], original)
            other = os.path.join(root, "00000053.sav")
            with open(other, "wb") as stream:
                stream.write(save(frame=7))
            corpus.add("pc", [other], origin="gaming-pc:D:/Save/")
            self.assertEqual(corpus.entry("pc-00000053")["original"], "gaming-pc:D:/Save/00000053.sav")
            self.assertEqual(corpus.maps(corpus.entry("pc-00000052")), corpus.path("maps", "pc"))
            self.assertTrue(os.path.isfile(corpus.path("maps", "pc", "corridors", "corridors.endmap")))

    def test_the_report_has_a_row_per_save(self):
        entry = {"source": "mac", "modified": "2026-12-28 21:04", "reference": {"loadCrc": "C647AE63"}}
        rows = [("mac-00000003", entry, save_corpus.read_header(save()), save_corpus.parse_load_log(LOADED, 0, False),
                 True, "загрузился, игра идёт")]
        text = save_corpus.report(rows, "END", 900)
        self.assertIn("Сейвы: 1, не прошли: 0.", text)
        self.assertIn("| mac-00000003 | mac, 2026-12-28 21:04 | END 0.1.5 (ce36ccd91) | MAP:BayOfPigs | 51682 | "
                      "C647AE63 | C647AE63 = | 26005 080FB74E | ✅ загрузился, игра идёт |", text)

    def test_a_known_failure_stays_red_with_its_card_and_is_not_counted(self):
        crashed = save_corpus.parse_load_log("", 139, False)
        entry = {"source": "pc", "expect": "foreign", "knownFailure": "#1356"}
        passed, words = save_corpus.verdict(entry, crashed, 900)
        rows = [("pc-documents-00000000", entry, save_corpus.read_header(save()), crashed, passed, words)]
        self.assertFalse(save_corpus.counted(rows[0]))
        self.assertTrue(save_corpus.counted(rows[0][:1] + ({"expect": "foreign"},) + rows[0][2:]))
        text = save_corpus.report(rows, "END", 900)
        self.assertIn("Сейвы: 1, не прошли: 1 (известных, с карточкой: 1).", text)
        self.assertIn("❌ чужой формат: игра упала (код 139); известно: #1356 |", text)


if __name__ == "__main__":
    unittest.main()
