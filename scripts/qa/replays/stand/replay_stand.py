#!/usr/bin/env python3
"""The replay stand: the owner's replays from his machines, played headless by the build that recorded them.

The owner sets tasks with a replay ("I played, here is the replay, look"). The stand takes every replay from the
gaming PC and the Mac, reads which END commit recorded it (replay_header.py), builds that commit for Linux (in
the CI's Docker image, one build at a time, kept for the next replay of that build), plays the replay without a
window and compares every CRC the replay holds. A mismatch is a desync: a release blocker. The result goes into a
Markdown report for the card that asked.

    replay_stand.py --stand DIR fetch                 take new replays and user maps from the machines
    replay_stand.py --stand DIR list                  the stored replays, newest first, with their last result
    replay_stand.py --stand DIR build COMMIT          build a commit (kept in DIR/builds/<commit>/)
    replay_stand.py --stand DIR play ID [--trace] [--force]
                                                      play one stored replay (ID: its id or a prefix)
    replay_stand.py --stand DIR run [--no-fetch] [--trace] [--limit N]
                                                      fetch, play every replay not played yet, write a report
    replay_stand.py --stand DIR report [ID ...]       the report of these replays (default: all) to stdout

A build that failed is remembered (builds/<commit>.failed) and not built again, except by build --force or
play --force; a failure that is not the commit's (docker, memory, the network) is not remembered.

Replays of one build are never played by another: old replays do not play in new builds (the simulation changes
on purpose; the owner decided on 19.12.2026 not to migrate replays), so the stand keeps a build per commit.
A replay without a commit in its header (EA's, END before 0.1.0) is listed, not played.

DIR/stand.json (written once by hand on the stand machine, no secrets in it):
    {"machines": {
        "pc":  {"kind": "windows", "ssh": "user@host", "outbox": "D:/ci/replay-stand/outbox"},
        "mac": {"kind": "macos", "ssh": "mac", "userData": "Library/Application Support/GeneralsX/GeneralsZH"}},
     "ciEnvFile": "/mnt/data/ci/actions-runner-generals/.env",   # GENERALSX_DOCKER_IMAGE and the vcpkg folders
     "gameData": {"zh": ".../GeneralsZH", "generals": ".../Generals"},   # read only
     "repository": "https://github.com/fnc12/END.git",
     "cpus": 4, "memoryGb": 12, "timeoutSeconds": 3600}

Layout of DIR: inbox/<machine>/ (the last fetch as it came), replays/<id>.rep and <id>.json (id: the first 16
hex digits of the file's SHA-256; the json has the header and where the file was found), maps/<machine>/ (the
machine's user maps with lower case paths, as the Linux build looks them up), extra-maps/ (put there by hand: user
maps no machine has any more, e.g. "Bay of Pigs" before 0.1.6, when it was a user map; a machine's own map of the
same name wins), src/ (the clone the builds are made in), builds/<commit>/ (END, its libraries, generalsx.big and
EndMaps.big: END's official maps, "Straight to Hormuz", "Bay of Pigs" since 0.1.6 and "Pripyat V3", which the game
takes only from that archive next to it, made by that commit's scripts/release/build-end-maps.sh with that commit's
end-editor-cli where the commit has the script), results/<id>/ (game.log, crc.txt, result.json,
with --trace trace.sqlite, overview.txt, timeline.txt and map.png where matplotlib is), reports/<time>.md.
"""
import argparse
import contextlib
import datetime
import fcntl
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import replay_header  # noqa: E402

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, "..", "..", "..", ".."))
WINDOWS_STAGE_SCRIPT = os.path.join(SCRIPT_DIR, "stage-owner-replays-windows.ps1")
TRACE_SUMMARY = os.path.join(PROJECT_ROOT, "scripts", "qa", "replays", "trace_summary.py")
sys.path.insert(0, os.path.join(PROJECT_ROOT, "scripts", "tooling"))
import build_big  # noqa: E402
LOGIC_FRAMES_PER_SECOND = 30
SSH_OPTIONS = ["-o", "BatchMode=yes", "-o", "ConnectTimeout=10"]
# The loose stock files the game looks up in its working directory (run-replay-tests-linux.sh).
LOOSE_SCRIPTS = ["SkirmishScripts.scb", "MultiplayerScripts.scb", "Scripts.ini"]
COMPARE_LINE = re.compile(r"REPLAY_CRC_COMPARE frame=(\d+) inGame=0x([0-9A-F]+) replay=0x([0-9A-F]+) (match|MISMATCH)")
# The map of the game options ("M=81userdata/maps/straight to hormuz/..."): a user map's folder.
USER_MAP = re.compile(r"userdata/maps/([^/]+)")
GAME_TIME_LINE = re.compile(r"Game Time: (\d+):(\d+)/(\d+):(\d+)")
STATUS_TEXT = {
    "passed": "сошлось",
    "desync": "РАССИНХРОН",
    "noCompare": "ни одного сравнения CRC",
    "failed": "игра упала",
    "timeout": "не доиграл за отведённое время",
    "noCommit": "в повторе нет коммита сборки",
    "buildFailed": "сборка не собралась",
    "unknownCommit": "коммита нет в репозитории",
    "standError": "сбой стенда, повторю при следующем запуске",
}
# docker's own failure (125) and a container killed for memory (137) say nothing about the commit: not remembered
# as "does not build", the next run builds it again.
TRANSIENT_BUILD_EXIT_CODES = (125, 137)

END_MAPS_SCRIPT = os.path.join("scripts", "release", "build-end-maps.sh")


class StandError(RuntimeError):
    pass


class UnknownCommit(StandError):
    """The commit is not in the repository (the clone and the fetch worked)."""


def replay_id(data):
    return hashlib.sha256(data).hexdigest()[:16]


def frame_time(frame):
    seconds = frame // LOGIC_FRAMES_PER_SECOND
    return f"{seconds // 60}:{seconds % 60:02}"


def parse_game_log(text, exit_code, timed_out):
    """The result of one headless replay run from the game's output (Recorder.cpp, ReplaySimulation.cpp)."""
    compares = []
    for match in COMPARE_LINE.finditer(text):
        compares.append((int(match.group(1)), match.group(2), match.group(3), match.group(4) == "match"))
    mismatches = [compare for compare in compares if not compare[3]]
    reached = None
    for match in GAME_TIME_LINE.finditer(text):
        reached = int(match.group(1)) * 60 + int(match.group(2))
    if mismatches:
        status = "desync"
    elif timed_out:
        status = "timeout"
    elif exit_code != 0:
        status = "failed"
    elif not compares:
        # Exit 0 without a compared CRC (the map did not load, the replay is too short) proves nothing.
        status = "noCompare"
    else:
        status = "passed"
    result = {
        "status": status,
        "exitCode": exit_code,
        "compares": len(compares),
        "lastComparedFrame": compares[-1][0] if compares else None,
        "reachedSeconds": reached,
    }
    if mismatches:
        frame, in_game, recorded, _ = mismatches[0]
        result["firstMismatch"] = {"frame": frame, "time": frame_time(frame), "inGame": in_game, "replay": recorded}
        matched_before = [compare[0] for compare in compares if compare[3] and compare[0] < frame]
        result["lastMatchFrame"] = matched_before[-1] if matched_before else None
    notes = []
    for line in text.splitlines():
        if "REPLAY_MAP" in line or "REPLAY_START_SAVE" in line or "Cannot open replay" in line:
            notes.append(line.strip())
    result["notes"] = notes[:5]
    return result


def crc_lines(text):
    return "".join(f"{match.group(1)} {match.group(2)}\n" for match in COMPARE_LINE.finditer(text))


def copy_lower_case(source, target):
    """Copy a maps folder with every path in lower case: the Linux build looks user maps up by the lower case name
    the replay has ("userdata/maps/corridors"), and the owner's folders are "Corridors/Corridors.endmap"."""
    for root, _directories, files in os.walk(source):
        relative = os.path.relpath(root, source)
        target_root = target if relative == "." else os.path.join(target, relative.lower())
        os.makedirs(target_root, exist_ok=True)
        for name in files:
            shutil.copy2(os.path.join(root, name), os.path.join(target_root, name.lower()))


def read_windows_index(path):
    """index.tsv of stage-owner-replays-windows.ps1: id, size, last write time (UTC), folder, file name."""
    entries = []
    with open(path, encoding="utf-8-sig") as stream:
        for line in stream:
            parts = line.rstrip("\r\n").split("\t")
            if len(parts) == 5:
                entries.append({"id": parts[0], "modified": parts[2], "folder": parts[3], "name": parts[4]})
    return entries


class Stand:
    def __init__(self, directory, config):
        self.directory = directory
        self.config = config

    @staticmethod
    def open(directory):
        path = os.path.join(directory, "stand.json")
        if not os.path.isfile(path):
            raise StandError(f"no {path}: see the top of {os.path.basename(__file__)}")
        with open(path, encoding="utf-8") as stream:
            return Stand(directory, json.load(stream))

    def path(self, *parts):
        return os.path.join(self.directory, *parts)

    # Storage.

    def store_replay(self, data, machine, folder, name, modified):
        """Keep a replay under its id and remember where it was found. Returns (id, new)."""
        identifier = replay_id(data)
        os.makedirs(self.path("replays"), exist_ok=True)
        replay_path = self.path("replays", f"{identifier}.rep")
        info_path = self.path("replays", f"{identifier}.json")
        new = not os.path.isfile(replay_path)
        if new:
            with open(replay_path, "wb") as stream:
                stream.write(data)
        info = self.replay_info(identifier) if os.path.isfile(info_path) else None
        if info is None:
            try:
                header = replay_header.read_header(data[:64 * 1024])
            except replay_header.ReplayHeaderError as error:
                header = {"error": str(error)}
            info = {"id": identifier, "size": len(data), "header": header, "sources": []}
        source = {"machine": machine, "folder": folder, "name": name, "modified": modified}
        known = [(entry["machine"], entry["folder"], entry["name"]) for entry in info["sources"]]
        if (machine, folder, name) not in known:
            info["sources"].append(source)
        with open(info_path, "w", encoding="utf-8") as stream:
            json.dump(info, stream, ensure_ascii=False, indent=1)
        return identifier, new

    def replay_info(self, identifier):
        with open(self.path("replays", f"{identifier}.json"), encoding="utf-8") as stream:
            return json.load(stream)

    def replay_ids(self):
        if not os.path.isdir(self.path("replays")):
            return []
        identifiers = [name[:-5] for name in os.listdir(self.path("replays")) if name.endswith(".json")]
        return sorted(identifiers, key=lambda identifier: self.newest_source(identifier), reverse=True)

    def newest_source(self, identifier):
        return max((source["modified"] for source in self.replay_info(identifier)["sources"]), default="")

    def resolve_id(self, prefix):
        matches = [identifier for identifier in self.replay_ids() if identifier.startswith(prefix)]
        if len(matches) != 1:
            raise StandError(f"{len(matches)} replays match {prefix!r}")
        return matches[0]

    def result(self, identifier):
        path = self.path("results", identifier, "result.json")
        if not os.path.isfile(path):
            return None
        with open(path, encoding="utf-8") as stream:
            return json.load(stream)

    def write_result(self, identifier, result):
        os.makedirs(self.path("results", identifier), exist_ok=True)
        with open(self.path("results", identifier, "result.json"), "w", encoding="utf-8") as stream:
            json.dump(result, stream, ensure_ascii=False, indent=1)

    def pending_ids(self):
        """Not played yet, or the last try failed for the stand's own reason."""
        return [identifier for identifier in self.replay_ids()
                if self.result(identifier) is None or self.result(identifier)["status"] == "standError"]

    # Fetching.

    def ingest_windows(self, machine, inbox):
        stored = []
        for entry in read_windows_index(os.path.join(inbox, "replays", "index.tsv")):
            with open(os.path.join(inbox, "replays", f"{entry['id']}.rep"), "rb") as stream:
                data = stream.read()
            stored.append(self.store_replay(data, machine, entry["folder"], entry["name"], entry["modified"]))
        self.replace_maps(machine, [os.path.join(inbox, "maps", name) for name in sorted(os.listdir(os.path.join(inbox, "maps")))]
                          if os.path.isdir(os.path.join(inbox, "maps")) else [])
        return stored

    def ingest_macos(self, machine, inbox):
        stored = []
        replays = os.path.join(inbox, "Replays")
        for name in sorted(os.listdir(replays)) if os.path.isdir(replays) else []:
            path = os.path.join(replays, name)
            if not name.lower().endswith(".rep") or not os.path.isfile(path):
                continue
            modified = datetime.datetime.fromtimestamp(os.path.getmtime(path), datetime.timezone.utc)
            with open(path, "rb") as stream:
                data = stream.read()
            stored.append(self.store_replay(data, machine, self.config["machines"][machine]["userData"] + "/Replays",
                                            name, modified.strftime("%Y-%m-%dT%H:%M:%SZ")))
        self.replace_maps(machine, [os.path.join(inbox, "Maps")])
        return stored

    def replace_maps(self, machine, sources):
        target = self.path("maps", machine)
        if os.path.isdir(target):
            shutil.rmtree(target)
        os.makedirs(target)
        for source in sources:
            if os.path.isdir(source):
                copy_lower_case(source, target)

    def fetch(self, machines=None):
        report = []
        for machine, settings in self.config["machines"].items():
            if machines and machine not in machines:
                continue
            inbox = self.path("inbox", machine)
            if os.path.isdir(inbox):
                shutil.rmtree(inbox)
            os.makedirs(inbox)
            try:
                if settings["kind"] == "windows":
                    self.pull_windows(settings, inbox)
                    stored = self.ingest_windows(machine, inbox)
                else:
                    self.pull_macos(settings, inbox)
                    stored = self.ingest_macos(machine, inbox)
            except (StandError, OSError, subprocess.SubprocessError) as error:
                report.append(f"{machine}: не забрал ({error})")
                continue
            new = sum(1 for _identifier, is_new in stored if is_new)
            report.append(f"{machine}: {len(stored)} повторов, новых {new}")
        return report

    def pull_windows(self, settings, inbox):
        outbox = settings["outbox"].rstrip("/")
        stand_folder = outbox.rsplit("/", 1)[0]
        script = f"{stand_folder}/stage-owner-replays-windows.ps1"
        ssh = ["ssh", *SSH_OPTIONS, settings["ssh"]]
        run([*ssh, f"if not exist \"{windows_path(stand_folder)}\" mkdir \"{windows_path(stand_folder)}\""], timeout=60)
        run(["scp", "-q", *SSH_OPTIONS, WINDOWS_STAGE_SCRIPT, f"{settings['ssh']}:{script}"], timeout=60)
        run([*ssh, f"powershell -NoProfile -ExecutionPolicy Bypass -File \"{windows_path(script)}\" "
                   f"-Outbox \"{windows_path(outbox)}\""], timeout=600)
        pipe_tar([*ssh, f"tar -cf - -C {outbox} ."], inbox)

    def pull_macos(self, settings, inbox):
        folder = settings["userData"].replace('"', '\\"')
        command = f"cd \"{folder}\" && tar -cf - $(ls -d Replays Maps 2>/dev/null)"
        pipe_tar(["ssh", *SSH_OPTIONS, settings["ssh"], command], inbox)

    # Building.

    def ci_environment(self):
        """GENERALSX_* settings of the CI runner (image, vcpkg folders): only those keys are read."""
        values = {}
        with open(self.config["ciEnvFile"], encoding="utf-8") as stream:
            for line in stream:
                key, separator, value = line.strip().partition("=")
                if separator and key in ("GENERALSX_DOCKER_IMAGE", "GENERALSX_VCPKG_ROOT",
                                         "GENERALSX_VCPKG_BINARY_CACHE", "GENERALSX_VCPKG_DOWNLOADS"):
                    values[key] = value.strip().strip('"')
        return values

    def full_commit(self, commit):
        source = self.path("src")
        if not os.path.isdir(os.path.join(source, ".git")):
            run(["git", "clone", "-q", self.config["repository"], source], timeout=1800)
        try:
            return run(["git", "-C", source, "rev-parse", "--verify", "-q", f"{commit}^{{commit}}"]).strip()
        except StandError:
            run(["git", "-C", source, "fetch", "-q", "origin", "+refs/heads/*:refs/remotes/origin/*", "--tags"], timeout=600)
        try:
            return run(["git", "-C", source, "rev-parse", "--verify", "-q", f"{commit}^{{commit}}"]).strip()
        except StandError:
            return None

    def build(self, commit, force=False, retry_failed=False):
        """The folder with END of this commit, built if needed; None when it does not build (see <commit>.failed).
        force builds again even a kept build; retry_failed builds again only a failed one. UnknownCommit when the
        repository has no such commit, StandError when building did not work for a reason that is not the commit's."""
        full = self.full_commit(commit)
        if full is None:
            raise UnknownCommit(f"unknown commit {commit}")
        target = self.path("builds", full)
        failed = self.path("builds", f"{full}.failed")
        if self.complete_build(full, target) and not force:
            return target
        if os.path.isfile(failed) and not (force or retry_failed):
            return None
        os.makedirs(self.path("builds"), exist_ok=True)
        source = self.path("src")
        self.checkout(full)
        end_maps = os.path.isfile(os.path.join(source, END_MAPS_SCRIPT))
        environment = self.ci_environment()
        uid_gid = f"{os.getuid()}:{os.getgid()}"
        container = f"replay-stand-build-{full[:12]}"
        command = ["docker", "run", "--rm", "--name", container, "--user", uid_gid,
                   "--cpus", str(self.config.get("cpus", 4)), "--memory", f"{self.config.get('memoryGb', 12)}g",
                   "-e", "HOME=/tmp/home", "-e", "XDG_CACHE_HOME=/tmp/cache", "-e", "VCPKG_ROOT=/opt/vcpkg",
                   "-e", "VCPKG_DOWNLOADS=/opt/vcpkg-downloads", "-e", "VCPKG_BINARY_SOURCES=clear;files,/opt/vcpkg-cache,read",
                   "-v", f"{source}:/work", "-v", f"{environment['GENERALSX_VCPKG_ROOT']}:/opt/vcpkg",
                   "-v", f"{environment['GENERALSX_VCPKG_BINARY_CACHE']}:/opt/vcpkg-cache",
                   "-v", f"{environment['GENERALSX_VCPKG_DOWNLOADS']}:/opt/vcpkg-downloads"]
        if end_maps:
            # The map builders read Zero Hour's data (read only), the same as the replay's run.
            command += ["-v", f"{self.config['gameData']['zh']}:/data/GeneralsZH:ro",
                        "-v", f"{self.config['gameData']['generals']}:/data/Generals:ro"]
        command += ["-w", "/work", environment["GENERALSX_DOCKER_IMAGE"], "bash", "-c",
                    build_script(int(self.config.get("cpus", 4)), end_maps)]
        log_path = self.path("builds", f"{full}.log")
        code = self.run_container(command, container, log_path)
        if code in TRANSIENT_BUILD_EXIT_CODES:
            raise StandError(f"the build of {full[:9]} was cut off (docker exit {code}), log {log_path}")
        if code != 0:
            with open(failed, "w", encoding="utf-8") as stream:
                stream.write(f"exit {code}, log {log_path}\n")
            return None
        if os.path.isfile(failed):
            os.remove(failed)
        self.keep_runnable(os.path.join(source, "build", "linux64-deploy"), target)
        return target

    def complete_build(self, full, target):
        """A kept build is played only with all its commit makes: END and, where the commit has build-end-maps.sh,
        EndMaps.big (a build kept before the stand made the archive is built again, else the official maps are gone)."""
        if not os.path.isfile(os.path.join(target, "END")):
            return False
        return not self.has_end_maps_script(full) or os.path.isfile(os.path.join(target, "EndMaps.big"))

    def has_end_maps_script(self, full):
        try:
            run(["git", "-C", self.path("src"), "cat-file", "-e", f"{full}:{END_MAPS_SCRIPT}"])
        except StandError:
            return False
        return True

    def checkout(self, full):
        run(["git", "-C", self.path("src"), "checkout", "-q", "--force", "--detach", full])

    @staticmethod
    def run_container(command, container, log_path):
        """The exit code of a build container; a build that outlives four hours is cut off (StandError)."""
        with open(log_path, "w", encoding="utf-8") as log:
            process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT)
            try:
                return process.wait(timeout=4 * 3600)
            except subprocess.TimeoutExpired:
                subprocess.run(["docker", "kill", container], capture_output=True)
                process.wait()
                raise StandError(f"the build ran out of time, log {log_path}")

    @staticmethod
    def keep_runnable(build_root, target):
        """END with what it loads at run time, so the clone can build the next commit."""
        staging = f"{target}.partial"
        if os.path.isdir(staging):
            shutil.rmtree(staging)
        os.makedirs(staging)
        shutil.copy2(os.path.join(build_root, "GeneralsMD", "END"), staging)
        for big in (os.path.join(build_root, "GeneralsMD", "generalsx.big"), os.path.join(build_root, "generalsx.big")):
            if os.path.isfile(big):
                shutil.copy2(big, staging)
                break
        # END mounts EndMaps*.big found next to its executable (BIGFileSystem), the official maps are in it.
        end_maps = os.path.join(build_root, "EndMaps.big")
        if os.path.isfile(end_maps):
            shutil.copy2(end_maps, staging)
        library_folders = [build_root] + [os.path.join(build_root, "_deps", name)
                                          for name in ("sdl3-build", "sdl3_image-build", os.path.join("dxvk-src", "lib"))]
        for folder in library_folders:
            for name in os.listdir(folder) if os.path.isdir(folder) else []:
                if ".so" in name:
                    shutil.copy2(os.path.join(folder, name), staging, follow_symlinks=True)
        if os.path.isdir(target):
            shutil.rmtree(target)
        os.rename(staging, target)

    # Playing.

    def play(self, identifier, trace=False, force=False):
        known = self.result(identifier)
        if known is not None and known["status"] != "standError" and not force:
            return known
        info = self.replay_info(identifier)
        header = info["header"]
        commit = header.get("commit")
        if not commit:
            result = {"status": "noCommit", "build": header.get("buildString") or header.get("error")}
            self.write_result(identifier, result)
            return result
        try:
            build = self.build(commit, retry_failed=force)
        except UnknownCommit:
            result = {"status": "unknownCommit", "build": commit}
            self.write_result(identifier, result)
            return result
        except (StandError, OSError, subprocess.SubprocessError) as error:
            # The network, docker, the machine: not the replay's fault, played again by the next run.
            result = {"status": "standError", "build": commit, "error": str(error)[:300]}
            self.write_result(identifier, result)
            return result
        if build is None:
            result = {"status": "buildFailed", "build": commit, "log": self.path("builds", f"{self.full_commit(commit)}.log")}
            self.write_result(identifier, result)
            return result
        result = self.run_replay(identifier, info, build, trace)
        result["build"] = os.path.basename(build)
        self.write_result(identifier, result)
        return result

    def stage_maps(self, machine, target, build=None, replay_map=None):
        """The user maps a replay of this machine is played with: the machine's, then extra-maps/ for the maps it
        does not have (every path in lower case). A user map the replay names that is still missing is taken from
        the build's EndMaps.big when that has it: END's own maps were user maps in the builds before they went into
        the archive (Straight to Hormuz in 0.1.0), made by the same builders."""
        maps = self.path("maps", machine) if machine else None
        if maps and os.path.isdir(maps):
            shutil.copytree(maps, target)
        else:
            os.makedirs(target)
        extra = self.path("extra-maps")
        for name in sorted(os.listdir(extra)) if os.path.isdir(extra) else []:
            folder = os.path.join(target, name.lower())
            if os.path.isdir(os.path.join(extra, name)) and not os.path.exists(folder):
                copy_lower_case(os.path.join(extra, name), folder)
        wanted = USER_MAP.search(replay_map or "")
        end_maps = os.path.join(build, "EndMaps.big") if build else None
        if wanted and not os.path.exists(os.path.join(target, wanted.group(1))) and end_maps and os.path.isfile(end_maps):
            unpacked = os.path.join(os.path.dirname(target), "EndMaps")
            with contextlib.redirect_stdout(None):
                build_big.unpack_big(end_maps, unpacked)
            for name in os.listdir(os.path.join(unpacked, "Maps")) if os.path.isdir(os.path.join(unpacked, "Maps")) else []:
                if name.lower() == wanted.group(1):
                    copy_lower_case(os.path.join(unpacked, "Maps", name), os.path.join(target, name.lower()))
            shutil.rmtree(unpacked)

    def run_replay(self, identifier, info, build, trace):
        results = self.path("results", identifier)
        work = os.path.join(results, "work")
        if os.path.isdir(work):
            shutil.rmtree(work)
        user_data = os.path.join(work, "user")
        game_folder = os.path.join(work, "game")
        os.makedirs(os.path.join(user_data, "Replays"))
        os.makedirs(os.path.join(game_folder, "Data", "Scripts"))
        machine = info["sources"][0]["machine"] if info["sources"] else None
        self.stage_maps(machine, os.path.join(user_data, "Maps"), build, info["header"].get("map"))
        zero_hour = self.config["gameData"]["zh"]
        for name in LOOSE_SCRIPTS:
            loose = os.path.join(zero_hour, "Data", "Scripts", name)
            if os.path.isfile(loose):
                shutil.copy2(loose, os.path.join(game_folder, "Data", "Scripts"))
        replay = os.path.join(user_data, "Replays", "stand.rep")
        shutil.copy2(self.path("replays", f"{identifier}.rep"), replay)
        arguments = ["-headless", "-noaudio"]
        trace_path = os.path.join(results, "trace.sqlite")
        if trace:
            if os.path.isfile(trace_path):
                os.remove(trace_path)
            arguments += ["-replayTrace", trace_path, "-replayTracePositions", "150"]
        arguments += ["-replay", replay]
        environment = self.ci_environment()
        container = f"replay-stand-{identifier}"
        command = ["docker", "run", "--rm", "--name", container, "--user", f"{os.getuid()}:{os.getgid()}",
                   "--cpus", "2", "--memory", "8g", "--memory-swap", "8g", "--network", "none",
                   "-v", f"{results}:{results}", "-v", f"{build}:{build}:ro",
                   "-v", f"{zero_hour}:/data/GeneralsZH:ro", "-v", f"{self.config['gameData']['generals']}:/data/Generals:ro",
                   "-e", "HOME=/tmp", "-e", f"GENERALSX_USER_DATA_DIR={user_data}",
                   "-e", "CNC_GENERALS_ZH_PATH=/data/GeneralsZH", "-e", "CNC_GENERALS_PATH=/data/Generals",
                   "-e", f"LD_LIBRARY_PATH={build}", "-w", game_folder, environment["GENERALSX_DOCKER_IMAGE"],
                   "nice", "-n", "19", os.path.join(build, "END"), *arguments]
        timeout = int(self.config.get("timeoutSeconds", 3600))
        log_path = os.path.join(results, "game.log")
        started = datetime.datetime.now()
        timed_out = False
        with open(log_path, "w", encoding="utf-8", errors="replace") as log:
            process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT)
            try:
                code = process.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                timed_out = True
                subprocess.run(["docker", "kill", container], capture_output=True)
                code = process.wait()
        with open(log_path, encoding="utf-8", errors="replace") as log:
            text = log.read()
        with open(os.path.join(results, "crc.txt"), "w", encoding="utf-8") as stream:
            stream.write(crc_lines(text))
        result = parse_game_log(text, code, timed_out)
        result["seconds"] = int((datetime.datetime.now() - started).total_seconds())
        result["playedAt"] = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
        if trace and os.path.isfile(trace_path):
            result["trace"] = trace_path
            result.update(self.summarize_trace(results, trace_path))
        shutil.rmtree(work)
        return result


    @staticmethod
    def summarize_trace(results, trace_path):
        """What happened in the game, from the trace: the overview (players, the game's end) and a timeline per
        minute as text; the map picture only where matplotlib is installed (trace_summary.py)."""
        files = {}
        for name, arguments in (("overview", ["overview"]), ("timeline", ["timeline", "--minutes", "1"])):
            completed = subprocess.run([sys.executable, "-I", TRACE_SUMMARY, trace_path, *arguments],
                                       capture_output=True, text=True)
            if completed.returncode == 0:
                path = os.path.join(results, f"{name}.txt")
                with open(path, "w", encoding="utf-8") as stream:
                    stream.write(completed.stdout)
                files[name] = path
        map_png = os.path.join(results, "map.png")
        if subprocess.run([sys.executable, "-I", TRACE_SUMMARY, trace_path, "map", map_png],
                          capture_output=True).returncode == 0:
            files["map"] = map_png
        return files


def build_script(cpus, end_maps):
    """The build in the CI's image: END (z_generals) and, where the commit has build-end-maps.sh, its end-editor-cli
    and EndMaps.big made by them. The build folder is shared by the commits: the last commit's EndMaps.big goes first."""
    script = (
        "set -e; mkdir -p \"$HOME\" \"$XDG_CACHE_HOME\"; rm -f build/linux64-deploy/EndMaps.big; "
        "[[ -f build/linux64-deploy/build.ninja ]] || cmake --preset linux64-deploy -DRTS_BUILD_GENERALS=OFF "
        "-DRTS_BUILD_CORE_TOOLS=OFF -DRTS_BUILD_ZEROHOUR_TOOLS=OFF -DRTS_BUILD_GENERALS_TOOLS=OFF; "
        f"nice -n 19 cmake --build build/linux64-deploy --target z_generals -j {cpus}")
    if end_maps:
        script += (
            "; cmake -S Editor/core -B build/editor-cli -DCMAKE_BUILD_TYPE=Release -DEND_EDITOR_BUILD_TESTS=OFF; "
            f"nice -n 19 cmake --build build/editor-cli --target end-editor-cli -j {cpus}; "
            "CNC_GENERALS_ZH_PATH=/data/GeneralsZH CNC_GENERALS_PATH=/data/Generals nice -n 19 "
            "scripts/release/build-end-maps.sh build/editor-cli/end-editor-cli build/linux64-deploy/EndMaps.big")
    return script


def windows_path(path):
    return path.replace("/", "\\")


def run(command, timeout=120):
    completed = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
    if completed.returncode != 0:
        raise StandError(f"{command[0]} exit {completed.returncode}: {(completed.stderr or completed.stdout).strip()[:300]}")
    return completed.stdout


def pipe_tar(command, target):
    producer = subprocess.Popen(command, stdout=subprocess.PIPE)
    consumer = subprocess.run(["tar", "-xf", "-", "-C", target], stdin=producer.stdout, capture_output=True, timeout=1200)
    producer.stdout.close()
    if producer.wait(timeout=60) != 0 or consumer.returncode != 0:
        raise StandError(f"tar from {command[-2]} failed: {consumer.stderr.decode(errors='replace').strip()[:300]}")


def describe_players(header):
    players = []
    for slot in header.get("slots", []):
        if slot["kind"] in ("human", "computer"):
            players.append(slot["name"] if slot["kind"] == "human" else f"ИИ {slot['name']}")
    return ", ".join(players)


def map_name(header):
    name = header.get("map") or ""
    return name.rsplit("/", 1)[-1].replace("%20", " ") or "?"


def result_text(result):
    if result is None:
        return "не проигран"
    status = result["status"]
    text = STATUS_TEXT.get(status, status)
    if status == "desync":
        mismatch = result["firstMismatch"]
        last_match = result.get("lastMatchFrame")
        text += f" на {mismatch['time']} (кадр {mismatch['frame']}"
        text += f", до этого сошлось до кадра {last_match})" if last_match else ", с первого сравнения)"
    elif status == "passed":
        text += f", сравнений CRC: {result['compares']}, последнее на {frame_time(result['lastComparedFrame'])}"
    elif status == "standError":
        text += f" ({result.get('error', '')[:120]})"
    elif status in ("noCompare", "failed", "timeout"):
        if result.get("reachedSeconds") is not None:
            text += f", дошёл до {result['reachedSeconds'] // 60}:{result['reachedSeconds'] % 60:02}"
        if result.get("notes"):
            text += f" ({result['notes'][0][:120]})"
    return text


def report(stand, identifiers):
    lines = ["Стенд повторов: повтор проигран без окна сборкой того коммита, которым записан (Linux), CRC сверены.", "",
             "| Где | Файл | Записан | Карта | Игроки | Длина | Сборка | Итог |", "|---|---|---|---|---|---|---|---|"]
    desyncs = []
    for identifier in identifiers:
        info = stand.replay_info(identifier)
        header = info["header"]
        result = stand.result(identifier)
        source = info["sources"][0] if info["sources"] else {"machine": "?", "name": "?"}
        names = ", ".join(sorted({entry["name"] for entry in info["sources"]}))
        if "error" in header:
            lines.append(f"| {source['machine']} | {names} | | | | | | не повтор: {header['error']} |")
            continue
        build = header.get("endVersion") or "-"
        if header.get("commit"):
            build += f" ({'~' if header.get('uncommittedChanges') else ''}{header['commit']})"
        length = frame_time(header["frameCount"])
        start = " с сейва" if header.get("start") == "saveGame" else ""
        text = result_text(result)
        if result and result["status"] == "desync":
            desyncs.append(f"{names}: {text}")
            text = f"**{text}**"
        lines.append(f"| {source['machine']} | {names} | {header['recordedAt']} | {map_name(header)}{start} | "
                     f"{describe_players(header)} | {length} | {build} | {text} |")
    lines.append("")
    if desyncs:
        lines.append("Рассинхрон - блокер релиза: " + "; ".join(desyncs) + ".")
    else:
        lines.append("Рассинхронов нет.")
    uncommitted = [identifier for identifier in identifiers if stand.replay_info(identifier)["header"].get("uncommittedChanges")]
    if uncommitted:
        lines.append("«~» перед коммитом: сборка была с несохранёнными правками, стенд играет чистый коммит.")
    return "\n".join(lines) + "\n"


def main(arguments):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--stand", required=True, help="the stand's folder (with stand.json)")
    commands = parser.add_subparsers(dest="command", required=True)
    fetch_parser = commands.add_parser("fetch")
    fetch_parser.add_argument("machines", nargs="*")
    commands.add_parser("list")
    build_parser = commands.add_parser("build")
    build_parser.add_argument("commit")
    build_parser.add_argument("--force", action="store_true")
    play_parser = commands.add_parser("play")
    play_parser.add_argument("id")
    play_parser.add_argument("--trace", action="store_true")
    play_parser.add_argument("--force", action="store_true")
    run_parser = commands.add_parser("run")
    run_parser.add_argument("--no-fetch", action="store_true")
    run_parser.add_argument("--trace", action="store_true")
    run_parser.add_argument("--limit", type=int, default=0)
    report_parser = commands.add_parser("report")
    report_parser.add_argument("ids", nargs="*")
    options = parser.parse_args(arguments)

    stand = Stand.open(os.path.abspath(options.stand))
    os.makedirs(stand.path("reports"), exist_ok=True)
    # One stand run at a time: builds share one clone, and the machine runs one build at a time.
    with open(stand.path("stand.lock"), "w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if options.command == "fetch":
            print("\n".join(stand.fetch(options.machines)))
        elif options.command == "list":
            for identifier in stand.replay_ids():
                info = stand.replay_info(identifier)
                names = ", ".join(sorted({f"{entry['machine']}:{entry['name']}" for entry in info["sources"]}))
                print(f"{identifier}  {stand.newest_source(identifier)}  {names}  {result_text(stand.result(identifier))}")
        elif options.command == "build":
            target = stand.build(options.commit, options.force)
            print(target or f"build failed: {stand.path('builds')}")
            return 0 if target else 1
        elif options.command == "play":
            identifier = stand.resolve_id(options.id)
            result = stand.play(identifier, options.trace, options.force)
            print(report(stand, [identifier]), end="")
            return 1 if result["status"] == "desync" else 0
        elif options.command == "run":
            if not options.no_fetch:
                print("\n".join(stand.fetch()))
            pending = stand.pending_ids()
            if options.limit:
                pending = pending[:options.limit]
            for identifier in pending:
                stand.play(identifier, options.trace)
            text = report(stand, pending) if pending else "Новых повторов нет.\n"
            path = stand.path("reports", datetime.datetime.now().strftime("%Y-%m-%d-%H%M%S") + ".md")
            with open(path, "w", encoding="utf-8") as stream:
                stream.write(text)
            print(text, end="")
            print(f"report: {path}")
            return 1 if any(stand.result(identifier)["status"] == "desync" for identifier in pending) else 0
        elif options.command == "report":
            identifiers = [stand.resolve_id(prefix) for prefix in options.ids] or stand.replay_ids()
            print(report(stand, identifiers), end="")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except StandError as error:
        print(f"replay_stand: {error}", file=sys.stderr)
        sys.exit(2)
