#!/usr/bin/env python3
"""The save corpus: the owner's saves and a save of every past release, loaded headless by a new build.

Every new build must load the saves of the past releases (rules.md, "Saves": one of the project's main rules, the
owner on 30.12.2026): before a build goes to the owner and before a release, every save of the corpus is loaded by
that build without a window, its logic CRC after the load is compared with the CRC the build that made it loads it
with, and the game goes on for some frames. A save that does not load must say why (the player's message), not fail
silently.

    save_corpus.py info SAVE...                       what a save's header says (END version, map, frame)
    save_corpus.py --corpus DIR add SOURCE FILE... [--maps FOLDER] [--origin FOLDER]
                                                      copy saves into the corpus (SOURCE: pc, mac, ...) and the
                                                      machine's user maps (FOLDER: its Maps folder, lower case paths);
                                                      --origin: the folder the files were copied from on the machine
    save_corpus.py --corpus DIR make GAME RELEASE [--commit C]
                                                      a save of a release's build GAME on each corpus map
    save_corpus.py --corpus DIR reference GAME --commit C
                                                      the load CRC of every save commit C made, loaded by its build
    save_corpus.py --corpus DIR check GAME [--frames N] [--jobs N] [--logs DIR] [--report FILE]
                                                      load every save with GAME: the table, exit code = failed saves

GAME is an END binary: a deployed one with its libraries next to it (the replay stand's builds/<commit>/END) or one
in a CMake build tree (build/linux64-deploy/GeneralsMD/END, as run-replay-tests-linux.sh finds its libraries).
With --docker IMAGE the game runs in that image (on a host whose libraries are older than the build's, the CI's
generalsx/linux-builder); without it, in this process's environment (the CI step, already in that image).
Game data: CNC_GENERALS_ZH_PATH and CNC_GENERALS_PATH (read only).

How a save is loaded: the game starts the EA map Tournament Desert (-testMap), at frame 2 loads the save instead
(-testMapLoadFile, Common/TestMapSaveLoadCheck.h: "TEST_MAP save_load ... crc_after=... end_version=..." or
"TEST_MAP error: loading the save ... reason='<the player's message>'") and plays on to the save's frame plus
--frames (default 900, 30 seconds of the game): "TEST_MAP logic_crc" and "TEST_MAP ok".

Layout of DIR (outside the repository: the saves hold the maps they were played on, EA's among them):
    saves/<name>.sav and <name>.json   the copy and what is known of it: where it came from ("source", "original",
                                       "modified", "sha256"), "maps" (the source whose user maps it is loaded
                                       with), "expect" ("load", or "foreign" for a save another game wrote, with
                                       "why"), "knownFailure" (the card of a failure found and not fixed yet: the
                                       row stays red, the exit code does not count it), and "reference"
                                       {"commit", "loadCrc", "frame", "crc"}: how the build that made it loads it
                                       and the CRC after --frames more
    maps/<source>/                     the user maps of the machine the saves came from: a save of a user map
                                       is loaded only where that map is (GameLogic looks up the map the save's
                                       game was started on), as on the owner's machine
    results/<time>/<name>.log          the game's log of each check
    reports/<time>.md                  the table of each check
The originals are never touched: add copies them, nothing here deletes a save.
"""
import argparse
import concurrent.futures
import datetime
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

START_MAP = "Maps\\Tournament Desert\\Tournament Desert.map"
LOAD_FRAME = 2
RELEASE_SAVE_FRAME = 600
LOOSE_SCRIPTS = ("SkirmishScripts.scb", "MultiplayerScripts.scb", "Scripts.ini")
# The maps a release save is made on: an EA map, and END's first map with END triggers (from the build's
# EndMaps.big, as a user map: it was one before it went into the archive).
RELEASE_MAPS = (
    {"name": "tournament-desert", "testMap": START_MAP},
    {"name": "hormuz", "endMap": "Straight to Hormuz"},
)
END_VERSION = re.compile(r"^END (\S+) \(([~0-9a-f]+)\)$")
SAVE_LOAD = re.compile(r"^TEST_MAP save_load frame=\d+ loaded_frame=(\d+) crc_before=[0-9A-F]{8} "
                       r"crc_after=([0-9A-F]{8}) file='[^']*' end_version='([^']*)'$", re.M)
LOAD_ERROR = re.compile(r"^TEST_MAP error: (loading the save of frame \d+ failed \(code (\d+)\) reason='([^']*)'"
                        r"|the save '[^']*' cannot be read)$", re.M)
LOGIC_CRC = re.compile(r"^TEST_MAP logic_crc frame=(\d+) crc=([0-9A-F]{8})$", re.M)
RESULT = re.compile(r"^TEST_MAP (ok|error) frames=(\d+) ", re.M)
BLOCK_ERROR = re.compile(r"^\[SaveLoad\] ERROR .*$", re.M)


class CorpusError(Exception):
    pass


# The save's header.

class SaveReader:
    """Reads what GameState::xfer wrote: the blocks (a token with its length in one byte, the block's size in four
    bytes, its data) up to SG_EOF."""

    def __init__(self, data):
        self.data = data
        self.position = 0

    def take(self, size):
        if self.position + size > len(self.data):
            raise CorpusError("the file ends inside a block")
        chunk = self.data[self.position:self.position + size]
        self.position += size
        return chunk

    def byte(self):
        return self.take(1)[0]

    def short(self):
        return struct.unpack("<H", self.take(2))[0]

    def integer(self):
        return struct.unpack("<i", self.take(4))[0]

    def ascii(self):
        return self.take(self.byte()).decode("latin-1")

    def unicode(self):
        # XferSave::xferUnicodeString: the count of UTF-16 code units in one byte, then the units.
        return self.take(2 * self.byte()).decode("utf-16-le", errors="replace")

    def blocks(self):
        """{token: (offset of its data, size)} of every block of the file."""
        found = {}
        while self.position < len(self.data):
            token = self.ascii()
            if token == "SG_EOF":
                break
            size = self.integer()
            found[token] = (self.position, size)
            self.take(size)
        return found


def read_header(data):
    """What the load menu shows of a save and the frame it was made at. Fields a reader cannot read are None; "error"
    says why the file is not a save this reader knows (a newer game state version is another game's format)."""
    header = {"gameStateVersion": None, "endVersion": None, "commit": None, "map": None, "description": None,
              "campaign": None, "frame": None, "error": None}
    try:
        blocks = SaveReader(data).blocks()
    except CorpusError as error:
        header["error"] = str(error)
        return header
    if "CHUNK_GameState" not in blocks:
        header["error"] = "no CHUNK_GameState"
        return header
    if "CHUNK_GameLogic" in blocks:
        offset, size = blocks["CHUNK_GameLogic"]
        if size >= 5:
            # GameLogic::xfer: its version, then the logic frame.
            header["frame"] = struct.unpack("<I", data[offset + 1:offset + 5])[0]
    offset, size = blocks["CHUNK_GameState"]
    reader = SaveReader(data[offset:offset + size])
    try:
        version = reader.byte()
        header["gameStateVersion"] = version
        if version > 3:
            header["error"] = f"game state version {version}, END writes 3 (another game's save)"
            return header
        if version >= 2:
            reader.integer()  # the save file type
            reader.ascii()  # the mission map name
        for _ in range(8):
            reader.short()  # the date and time
        header["description"] = reader.unicode()
        header["map"] = reader.ascii()
        campaign = reader.ascii()
        reader.integer()  # the mission number
        header["campaign"] = campaign or None
        if version >= 3:
            header["endVersion"] = reader.ascii()
            match = END_VERSION.match(header["endVersion"])
            if match:
                header["commit"] = match.group(2)
    except CorpusError as error:
        header["error"] = f"CHUNK_GameState: {error}"
    return header


def read_save_header(path):
    with open(path, "rb") as stream:
        return read_header(stream.read())


def same_commit(first, second):
    """Two commits given as prefixes of any length: the same when the shorter begins the longer."""
    if not first or not second:
        return False
    first, second = first.lstrip("~"), second.lstrip("~")
    length = min(len(first), len(second))
    return length >= 7 and first[:length] == second[:length]


# The game's log.

def parse_load_log(text, exit_code, timed_out):
    """What one check's log says: the load (loaded, the frame, the CRC after it, the END version the game read),
    the player's message when the load failed, and the play after it (the last CRC, ok)."""
    result = {"exitCode": exit_code, "timedOut": timed_out, "loaded": False, "loadedFrame": None, "loadCrc": None,
              "endVersion": None, "refusal": None, "reason": None, "blockError": None, "frame": None, "crc": None,
              "ok": False}
    load = SAVE_LOAD.search(text)
    if load:
        result.update(loaded=True, loadedFrame=int(load.group(1)), loadCrc=load.group(2), endVersion=load.group(3))
    error = LOAD_ERROR.search(text)
    if error:
        result["refusal"] = error.group(1)
        result["reason"] = error.group(3) or None
    block = BLOCK_ERROR.search(text)
    if block:
        result["blockError"] = block.group(0)
    crcs = LOGIC_CRC.findall(text)
    if crcs:
        result["frame"], result["crc"] = int(crcs[-1][0]), crcs[-1][1]
    outcome = RESULT.search(text)
    result["ok"] = bool(outcome and outcome.group(1) == "ok") and exit_code == 0 and not timed_out
    return result


def verdict(entry, result, frames):
    """(passed, the table's words) of one save: an END save passes when it loads with the CRC its own build loads it
    with (where that is known) and the game plays on to its frame plus `frames`; another game's save passes when the
    game refuses it without a crash and tells the player why (a silent refusal is what the player sees as a broken
    menu)."""
    reference = entry.get("reference") or {}
    if entry.get("expect") == "foreign":
        if result["loaded"]:
            return True, "загрузился (чужой формат)"
        if result["timedOut"] or result["exitCode"] not in (0, 1):
            return False, f"чужой формат: игра упала (код {result['exitCode']})"
        if result["reason"]:
            return True, f"чужой формат, отказ: «{result['reason']}»"
        return False, "чужой формат, отказ без сообщения игроку"
    if not result["loaded"]:
        if result["timedOut"]:
            return False, "не загрузился: игра зависла"
        if result["reason"]:
            return False, f"не загрузился: «{result['reason']}»"
        if result["refusal"]:
            return False, f"не загрузился без сообщения игроку: {result['refusal']}"
        return False, f"не загрузился, игра вышла с кодом {result['exitCode']}"
    if reference.get("loadCrc") and result["loadCrc"] != reference["loadCrc"]:
        return False, (f"CRC после загрузки {result['loadCrc']}, "
                       f"своя сборка {reference['loadCrc']}")
    target = result["loadedFrame"] + frames
    if not result["ok"] or result["frame"] is None or result["frame"] < target:
        last_frame = result["frame"] or result["loadedFrame"]
        return False, f"загрузился, но дальше кадра {last_frame} не пошёл"
    return True, "загрузился, игра идёт"


# Running the game.

class Game:
    """An END binary and how to start it headless with a throwaway user folder."""

    def __init__(self, path, docker_image=None, timeout=900):
        self.path = os.path.abspath(path)
        if not os.access(self.path, os.X_OK):
            raise CorpusError(f"not an executable: {path}")
        self.docker_image = docker_image
        self.timeout = timeout
        self.zero_hour = os.path.realpath(
            os.environ.get("CNC_GENERALS_ZH_PATH", os.path.expanduser("~/GeneralsX/GeneralsZH")))
        self.generals = os.path.realpath(
            os.environ.get("CNC_GENERALS_PATH", os.path.expanduser("~/GeneralsX/Generals")))
        if not os.path.isdir(self.zero_hour):
            raise CorpusError(f"Zero Hour data not found: {self.zero_hour}")

    def folder(self):
        return os.path.dirname(self.path)

    def library_path(self):
        """Next to the binary, or for a binary of a CMake build tree, the build root and its fetched libraries."""
        folders = [self.folder()]
        build_root = os.path.dirname(self.folder())
        if os.path.isfile(os.path.join(build_root, "CMakeCache.txt")):
            folders += [build_root] + [os.path.join(build_root, "_deps", name)
                                       for name in ("sdl3-build", "sdl3_image-build", os.path.join("dxvk-src", "lib"))]
        return ":".join(folder for folder in folders if os.path.isdir(folder))

    def end_maps(self):
        """The build's EndMaps.big (END's official maps), next to the binary or at the build root."""
        for folder in (self.folder(), os.path.dirname(self.folder())):
            path = os.path.join(folder, "EndMaps.big")
            if os.path.isfile(path):
                return path
        return None

    def profile(self, work):
        """A throwaway user folder and the working folder with the loose stock scripts (run-replay-tests-linux.sh)."""
        user = os.path.join(work, "user")
        game = os.path.join(work, "game")
        os.makedirs(os.path.join(user, "Save"))
        os.makedirs(os.path.join(user, "Maps"))
        os.makedirs(os.path.join(game, "Data", "Scripts"))
        for name in LOOSE_SCRIPTS:
            loose = os.path.join(self.zero_hour, "Data", "Scripts", name)
            if os.path.isfile(loose):
                shutil.copy2(loose, os.path.join(game, "Data", "Scripts"))
        return user, game

    def play(self, work, arguments, log_path):
        """Runs the game in `work` (made by profile) with `arguments`; (the log's text, exit code, timed out)."""
        user, game = os.path.join(work, "user"), os.path.join(work, "game")
        environment = {"HOME": "/tmp", "GENERALSX_USER_DATA_DIR": user, "CNC_GENERALS_ZH_PATH": self.zero_hour,
                       "CNC_GENERALS_PATH": self.generals, "LD_LIBRARY_PATH": self.library_path()}
        command = ["nice", "-n", "19", self.path, "-headless", "-noaudio", *arguments]
        container = None
        if self.docker_image:
            container = f"save-corpus-{os.path.basename(work)}"
            mounts = []
            for folder in sorted({work, self.zero_hour, self.generals, os.path.dirname(self.folder())}):
                mounts += ["-v", f"{folder}:{folder}" + ("" if folder == work else ":ro")]
            settings = [option for key, value in environment.items() for option in ("-e", f"{key}={value}")]
            command = ["docker", "run", "--rm", "--name", container, "--user", f"{os.getuid()}:{os.getgid()}",
                       "--cpus", "2", "--memory", "8g", "--memory-swap", "8g", "--network", "none", *mounts,
                       *settings, "-w", game, self.docker_image, *command]
            process_environment = None
        else:
            process_environment = dict(os.environ, **environment)
        timed_out = False
        with open(log_path, "w", encoding="utf-8", errors="replace") as log:
            process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, cwd=game, env=process_environment)
            try:
                code = process.wait(timeout=self.timeout)
            except subprocess.TimeoutExpired:
                timed_out = True
                if container:
                    subprocess.run(["docker", "kill", container], capture_output=True)
                process.kill()
                code = process.wait()
        with open(log_path, encoding="utf-8", errors="replace") as log:
            return log.read(), code, timed_out

    def load(self, save_path, frames, log_path, scratch, maps=None):
        """Loads the save at frame LOAD_FRAME of the start map and plays on `frames` frames past the save's own, with
        the user maps of the folder `maps`."""
        header = read_save_header(save_path)
        work = tempfile.mkdtemp(prefix="load-", dir=scratch)
        try:
            user, _ = self.profile(work)
            if maps and os.path.isdir(maps):
                shutil.copytree(maps, os.path.join(user, "Maps"), dirs_exist_ok=True)
            shutil.copy2(save_path, os.path.join(user, "Save", "Corpus.sav"))
            last_frame = (header["frame"] or 0) + frames
            arguments = ["-testMap", START_MAP, "-testMapSeed", "1", "-testMapSaveFrame", str(LOAD_FRAME),
                         "-testMapLoadFile", "Corpus.sav", "-testMapFrames", str(max(last_frame, LOAD_FRAME + 1))]
            text, code, timed_out = self.play(work, arguments, log_path)
        finally:
            shutil.rmtree(work, ignore_errors=True)
        return parse_load_log(text, code, timed_out)


def unpack_end_map(end_maps, name, target):
    """The map `name` of EndMaps.big (a BIG archive: big endian count and directory) to target/<name>/<name>.endmap."""
    with open(end_maps, "rb") as stream:
        data = stream.read()
    count = int.from_bytes(data[8:12], "big")
    position = 16
    wanted = f"/{name}.endmap".lower()
    for _ in range(count):
        offset = int.from_bytes(data[position:position + 4], "big")
        size = int.from_bytes(data[position + 4:position + 8], "big")
        end = data.index(b"\0", position + 8)
        path = data[position + 8:end].decode("latin-1")
        position = end + 1
        if path.replace("\\", "/").lower().endswith(wanted):
            folder = os.path.join(target, name)
            os.makedirs(folder, exist_ok=True)
            map_path = os.path.join(folder, f"{name}.endmap")
            with open(map_path, "wb") as output:
                output.write(data[offset:offset + size])
            return map_path
    return None


# The corpus.

class Corpus:
    def __init__(self, directory):
        self.directory = directory
        os.makedirs(self.path("saves"), exist_ok=True)

    def path(self, *parts):
        return os.path.join(self.directory, *parts)

    def names(self):
        return sorted(name[:-5] for name in os.listdir(self.path("saves")) if name.endswith(".json"))

    def entry(self, name):
        with open(self.path("saves", f"{name}.json"), encoding="utf-8") as stream:
            return json.load(stream)

    def write_entry(self, name, entry):
        path = self.path("saves", f"{name}.json")
        with open(f"{path}.partial", "w", encoding="utf-8") as stream:
            json.dump(entry, stream, ensure_ascii=False, indent=1)
            stream.write("\n")
        os.replace(f"{path}.partial", path)

    def save_path(self, name):
        return self.path("saves", f"{name}.sav")

    def maps(self, entry):
        return self.path("maps", entry["maps"]) if entry.get("maps") else None

    def add(self, source, files, maps=None, origin=None):
        """Copies each save (its time kept) as <source>-<file name>; a file the corpus already holds is skipped.
        With `maps`, that folder's user maps are copied to maps/<source>/ (over the ones there) for these saves."""
        if maps:
            shutil.copytree(maps, self.path("maps", source), dirs_exist_ok=True)
        known = {self.entry(name)["sha256"]: name for name in self.names()}
        lines = []
        for path in files:
            with open(path, "rb") as stream:
                data = stream.read()
            digest = hashlib.sha256(data).hexdigest()
            if digest in known:
                entry = self.entry(known[digest])
                if maps and not entry.get("maps"):
                    entry["maps"] = source
                    self.write_entry(known[digest], entry)
                lines.append(f"{path}: already in the corpus as {known[digest]}")
                continue
            name = f"{source}-{os.path.splitext(os.path.basename(path))[0]}"
            if os.path.exists(self.save_path(name)):
                name = f"{name}-{digest[:8]}"
            shutil.copy2(path, self.save_path(name))
            header = read_header(data)
            original = f"{origin.rstrip('/')}/{os.path.basename(path)}" if origin else os.path.abspath(path)
            entry = {"source": source, "original": original,
                     "modified": datetime.datetime.fromtimestamp(os.path.getmtime(path)).strftime("%Y-%m-%d %H:%M"),
                     "sha256": digest, "expect": "foreign" if header["error"] else "load"}
            if os.path.isdir(self.path("maps", source)):
                entry["maps"] = source
            if header["error"]:
                entry["why"] = header["error"]
            self.write_entry(name, entry)
            known[digest] = name
            lines.append(f"{path}: {name} ({describe(header)}, expect {entry['expect']})")
        return lines

    def make(self, game, release, commit, frames, scratch):
        """A save of `release` made by its build on each of RELEASE_MAPS, with the CRC that build loads it with and
        the CRC after `frames` more frames: the reference of later builds."""
        lines = []
        for release_map in RELEASE_MAPS:
            name = f"release-{release}-{release_map['name']}"
            if os.path.exists(self.save_path(name)):
                lines.append(f"{name}: already in the corpus")
                continue
            work = tempfile.mkdtemp(prefix="make-", dir=scratch)
            try:
                user, _ = game.profile(work)
                test_map = release_map.get("testMap")
                if release_map.get("endMap"):
                    end_maps = game.end_maps()
                    map_path = None
                    if end_maps:
                        map_path = unpack_end_map(end_maps, release_map["endMap"], os.path.join(user, "Maps"))
                    if map_path is None:
                        lines.append(f"{name}: the build has no {release_map['endMap']} in an EndMaps.big, not made")
                        continue
                    test_map = map_path
                arguments = ["-testMap", test_map, "-testMapSeed", "1", "-testMapAI", "1",
                             "-testMapSaveFrame", str(RELEASE_SAVE_FRAME),
                             "-testMapFrames", str(RELEASE_SAVE_FRAME + frames)]
                log_path = self.path("saves", f"{name}.make.log")
                text, code, timed_out = game.play(work, arguments, log_path)
                result = parse_load_log(text, code, timed_out)
                save = os.path.join(user, "Save", "TestMapSaveLoad.sav")
                if not (result["loaded"] and result["ok"] and os.path.isfile(save)):
                    lines.append(f"{name}: the build did not save and load its game (exit {code}), log {log_path}")
                    continue
                shutil.copy2(save, self.save_path(name))
                with open(save, "rb") as stream:
                    digest = hashlib.sha256(stream.read()).hexdigest()
            finally:
                shutil.rmtree(work, ignore_errors=True)
            header = read_save_header(self.save_path(name))
            entry = {"source": "release", "release": release, "map": release_map["name"],
                     "modified": datetime.datetime.now().strftime("%Y-%m-%d %H:%M"), "sha256": digest, "expect": "load",
                     "reference": {"commit": commit or header["commit"], "loadCrc": result["loadCrc"],
                                   "frame": result["frame"], "crc": result["crc"], "frames": frames}}
            self.write_entry(name, entry)
            lines.append(f"{name}: {describe(header)}, load CRC {result['loadCrc']}, "
                         f"frame {result['frame']} CRC {result['crc']}")
        return lines

    def reference(self, game, commit, frames, scratch, logs):
        """The saves `commit` made (their header's END version names it), loaded by its build: their reference."""
        lines = []
        os.makedirs(logs, exist_ok=True)
        for name in self.names():
            entry = self.entry(name)
            header = read_save_header(self.save_path(name))
            if entry.get("expect") != "load" or not same_commit(header["commit"], commit):
                continue
            result = game.load(self.save_path(name), frames, os.path.join(logs, f"{name}.log"), scratch,
                               self.maps(entry))
            if not (result["loaded"] and result["ok"]):
                lines.append(f"{name}: its own build did not load it and play on (log {logs}/{name}.log)")
                continue
            entry["reference"] = {"commit": commit, "loadCrc": result["loadCrc"], "frame": result["frame"],
                                  "crc": result["crc"], "frames": frames}
            self.write_entry(name, entry)
            lines.append(f"{name}: load CRC {result['loadCrc']}, frame {result['frame']} CRC {result['crc']}")
        return lines

    def check(self, game, frames, jobs, scratch, logs):
        """Every save loaded by `game`: [(name, entry, header, result, passed, words)] in the corpus's order."""
        os.makedirs(logs, exist_ok=True)
        names = self.names()

        def one(name):
            return game.load(self.save_path(name), frames, os.path.join(logs, f"{name}.log"), scratch,
                             self.maps(self.entry(name)))

        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, jobs)) as pool:
            results = list(pool.map(one, names))
        rows = []
        for name, result in zip(names, results):
            entry = self.entry(name)
            passed, words = verdict(entry, result, frames)
            rows.append((name, entry, read_save_header(self.save_path(name)), result, passed, words))
        return rows


def counted(row):
    """A failed save the exit code counts: not a known failure with its card."""
    return not row[4] and not row[1].get("knownFailure")


def describe(header):
    if header["error"]:
        return header["error"]
    made = header["endVersion"] or "before END 0.1.0"
    return f"{made}, {header['campaign'] + ' ' if header['campaign'] else ''}{header['map']}, frame {header['frame']}"


def report(rows, game_path, frames):
    """The Markdown table of a check."""
    failed = sum(1 for row in rows if not row[4])
    known = failed - sum(1 for row in rows if counted(row))
    summary = f"Сейвы: {len(rows)}, не прошли: {failed}"
    if known:
        summary += f" (известных, с карточкой: {known})"
    lines = [summary + f". Сборка: `{game_path}`, после загрузки {frames} кадров.", "",
             "| Сейв | Откуда, когда | Сделан | Карта | Кадр | CRC после загрузки | Своя сборка "
             "| Кадр дальше, CRC | Итог |",
             "|---|---|---|---|---|---|---|---|---|"]
    for name, entry, header, result, passed, words in rows:
        reference = entry.get("reference") or {}
        own = reference.get("loadCrc") or "нет сборки"
        if reference.get("loadCrc") and result["loadCrc"]:
            own = f"{reference['loadCrc']} {'=' if reference['loadCrc'] == result['loadCrc'] else '≠'}"
        played = f"{result['frame']} {result['crc']}" if result["crc"] and result["loaded"] else "-"
        if reference.get("crc") and result["crc"] and result["loaded"] and reference.get("frame") == result["frame"]:
            # The logic changes between builds on purpose (as with replays): a different CRC later is not a failure.
            played += " (= своей)" if reference["crc"] == result["crc"] else " (≠ своей)"
        made = header["endVersion"] or ("чужой формат" if header["error"] else "до END 0.1.0")
        where = entry.get("release") or entry.get("source", "?")
        when = entry.get("modified", "")
        if entry.get("knownFailure"):
            card = entry["knownFailure"]
            words += f"; прошёл, убрать knownFailure {card}" if passed else f"; известно: {card}"
        lines.append(f"| {name} | {where}, {when} | {made} | {header['map'] or '-'} | {header['frame'] or '-'} | "
                     f"{result['loadCrc'] or '-'} | {own} | {played} | {'✅' if passed else '❌'} {words} |")
    return "\n".join(lines) + "\n"


def main(arguments):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--corpus", help="the corpus's folder")
    parser.add_argument("--docker", help="run the game in this Docker image")
    parser.add_argument("--timeout", type=int, default=900, help="seconds per game run (default 900)")
    commands = parser.add_subparsers(dest="command", required=True)
    info_parser = commands.add_parser("info")
    info_parser.add_argument("saves", nargs="+")
    add_parser = commands.add_parser("add")
    add_parser.add_argument("source")
    add_parser.add_argument("files", nargs="+")
    add_parser.add_argument("--maps", help="the machine's user Maps folder")
    add_parser.add_argument("--origin", help="where the files are on the machine they came from")
    make_parser = commands.add_parser("make")
    make_parser.add_argument("game")
    make_parser.add_argument("release")
    make_parser.add_argument("--commit")
    make_parser.add_argument("--frames", type=int, default=900)
    reference_parser = commands.add_parser("reference")
    reference_parser.add_argument("game")
    reference_parser.add_argument("--commit", required=True)
    reference_parser.add_argument("--frames", type=int, default=900)
    check_parser = commands.add_parser("check")
    check_parser.add_argument("game")
    check_parser.add_argument("--frames", type=int, default=900)
    check_parser.add_argument("--jobs", type=int, default=2)
    check_parser.add_argument("--logs")
    check_parser.add_argument("--report")
    options = parser.parse_args(arguments)

    if options.command == "info":
        for path in options.saves:
            print(f"{path}: {describe(read_save_header(path))}")
        return 0
    if not options.corpus:
        parser.error("--corpus is needed")
    if not os.path.isdir(os.path.join(options.corpus, "saves")) and options.command in ("check", "reference"):
        raise CorpusError(f"no save corpus at {options.corpus} (saves/ missing)")
    corpus = Corpus(os.path.abspath(options.corpus))
    if options.command == "add":
        print("\n".join(corpus.add(options.source, options.files, options.maps, options.origin)))
        return 0
    game = Game(options.game, options.docker, options.timeout)
    stamp = datetime.datetime.now().strftime("%Y-%m-%d-%H%M%S")
    with tempfile.TemporaryDirectory(prefix="save-corpus-", dir=os.environ.get("TMPDIR")) as scratch:
        os.chmod(scratch, 0o777)  # the game in a container runs as this user, the folder is mounted from here
        if options.command == "make":
            print("\n".join(corpus.make(game, options.release, options.commit, options.frames, scratch)))
            return 0
        logs = os.path.abspath(getattr(options, "logs", None) or corpus.path("results", stamp))
        if options.command == "reference":
            print("\n".join(corpus.reference(game, options.commit, options.frames, scratch, logs)))
            return 0
        rows = corpus.check(game, options.frames, options.jobs, scratch, logs)
    text = report(rows, options.game, options.frames)
    report_path = options.report or corpus.path("reports", f"{stamp}.md")
    os.makedirs(os.path.dirname(os.path.abspath(report_path)), exist_ok=True)
    with open(report_path, "w", encoding="utf-8") as stream:
        stream.write(text)
    print(text, end="")
    print(f"report: {report_path}, logs: {logs}")
    return sum(1 for row in rows if counted(row))


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except CorpusError as error:
        print(f"save_corpus: {error}", file=sys.stderr)
        sys.exit(100)
