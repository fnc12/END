#!/usr/bin/env python3
"""Check -listMaps (docs/HOWTO/LIST_MAPS.md) with a throwaway user data folder, on any platform.

    check_list_maps.py <game> <map.endmap> [<work dir>]

<game> is GeneralsXZH.app / END.app (macOS), the END binary (Linux) or END.exe (Windows). The Zero Hour data comes
from CNC_GENERALS_ZH_PATH (and CNC_GENERALS_PATH), as for the other game tests. The user data folder gets:

    Maps/<name>/<name>.endmap      the given map, in its own folder        -> listed under Unofficial
    Maps/Misplaced/<name>.endmap   the same map in a folder of another name -> rejected: not in a folder of its own name
    Maps/Broken/Broken.map         a file that is not a map                 -> rejected: not a map the game can read
    Maps/__EditorTest/__EditorTest.endmap  the END Editor's Play test copy of the map (it holds the map's own name)
                                   -> rejected: the editor's test copy, in no tab (it showed as a second "Bay of Pigs"
                                      under Unofficial Maps once Bay of Pigs was in EndMaps.big)

and the check runs the game with -listMapsIdentitySearch -userDataDir <folder> (-listMaps and the replay list's search
of a map by its identity, twice) and reads its "LIST_MAPS " lines: the map must be in tab Unofficial, the three others
must be rejected with their reasons, the test copy listed in no tab, and -listMaps must not have written a MapCache.ini
into the folder. The first search computes the END identities of the maps (or takes them from the ones kept between
runs), the second, after another update of the map cache, computes and takes none: each opening of the replay list
computed them all again (card 1195). Exit code 0 when all hold.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

# The -listMaps run reads every map once: seconds on Windows, a few minutes on a busy Mac; a hung one fails here.
LIST_MAPS_TIMEOUT_SECONDS = 600


def game_command(game):
    if os.path.isdir(game):
        return [os.path.join(game, "Contents", "MacOS", "run.sh")], os.path.join(game, "Contents", "MacOS")
    return [game], os.path.dirname(game)


def library_path(game):
    # A Linux build tree's libraries, as scripts/qa/campaign/run-campaign-tests.sh finds them.
    folders = [os.path.dirname(game)]
    build_root = os.path.dirname(os.path.dirname(game))
    if os.path.isfile(os.path.join(build_root, "CMakeCache.txt")):
        for folder in ("", "_deps/sdl3-build", "_deps/sdl3_image-build", "_deps/dxvk-src/lib"):
            path = os.path.join(build_root, folder)
            if os.path.isdir(path):
                folders.append(path)
    return os.pathsep.join(folders)


def main():
    if len(sys.argv) < 3:
        print(__doc__, file=sys.stderr)
        return 100
    game = os.path.abspath(sys.argv[1])
    map_file = os.path.abspath(sys.argv[2])
    work_root = sys.argv[3] if len(sys.argv) > 3 else None
    name = os.path.splitext(os.path.basename(map_file))[0]

    work = tempfile.mkdtemp(prefix="list-maps-", dir=work_root)
    try:
        user_data = os.path.join(work, "user")
        maps = os.path.join(user_data, "Maps")
        os.makedirs(os.path.join(maps, name))
        shutil.copyfile(map_file, os.path.join(maps, name, name + ".endmap"))
        os.makedirs(os.path.join(maps, "Misplaced"))
        shutil.copyfile(map_file, os.path.join(maps, "Misplaced", name + ".endmap"))
        os.makedirs(os.path.join(maps, "Broken"))
        with open(os.path.join(maps, "Broken", "Broken.map"), "wb") as broken:
            broken.write(b"this is not a map\n" * 64)
        os.makedirs(os.path.join(maps, "__EditorTest"))
        shutil.copyfile(map_file, os.path.join(maps, "__EditorTest", "__EditorTest.endmap"))

        command, cwd = game_command(game)
        environment = dict(os.environ)
        environment["HOME"] = os.path.join(work, "home")  # macOS: the default user folder stays away from the real one
        os.makedirs(environment["HOME"])
        environment.pop("GENERALSX_USER_DATA_DIR", None)
        if sys.platform.startswith("linux"):
            environment["LD_LIBRARY_PATH"] = library_path(game) + os.pathsep + environment.get("LD_LIBRARY_PATH", "")
        started = time.monotonic()
        try:
            result = subprocess.run(command + ["-listMapsIdentitySearch", "-userDataDir", user_data], cwd=cwd, env=environment,
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=LIST_MAPS_TIMEOUT_SECONDS)
        except subprocess.TimeoutExpired:
            # The same line as scripts/ci/run-with-timeout.sh (subprocess.run has killed the game).
            print(f"TIMEOUT: {' '.join(command)} -listMapsIdentitySearch after {LIST_MAPS_TIMEOUT_SECONDS} s", file=sys.stderr)
            return 124
        seconds = time.monotonic() - started
        output = result.stdout.decode("utf-8", "replace")
        lines = [line for line in output.splitlines() if line.startswith("LIST_MAPS ")]
        for line in lines:
            print(line)
        print(f"-- exit code {result.returncode}, {seconds:.1f} s")

        failures = []
        if result.returncode != 0:
            failures.append(f"exit code {result.returncode}")
        if not any(line.startswith("LIST_MAPS ok ") for line in lines):
            failures.append("no 'LIST_MAPS ok' line")
        def normalized(text):
            return text.lower().replace("\\", "/")

        expected_file = normalized(os.path.join(maps, name, name + ".endmap"))
        listed = [line for line in lines if line.startswith("LIST_MAPS map tab=Unofficial ")]
        if not any(f"file='{expected_file}'" in normalized(line) for line in listed):
            failures.append(f"{expected_file} is not listed under Unofficial")
        rejected = [line for line in lines if line.startswith("LIST_MAPS rejected tab=Unofficial ")]
        if not any("misplaced" in line.lower() and "not in a folder of its own name" in line for line in rejected):
            failures.append("the misplaced map is not rejected as 'not in a folder of its own name'")
        if not any("broken.map" in line.lower() and "not a map the game can read" in line for line in rejected):
            failures.append("Broken.map is not rejected as 'not a map the game can read'")
        if any("__editortest" in line.lower() for line in lines if line.startswith("LIST_MAPS map ")):
            failures.append("the END Editor's test copy __EditorTest.endmap is listed in a tab")
        if not any("__editortest.endmap" in line.lower() and "the END Editor's Play test copy" in line
                   for line in rejected):
            failures.append("__EditorTest.endmap is not rejected as the END Editor's Play test copy")
        searches = {}
        for line in lines:
            match = re.match(r"LIST_MAPS identity_search pass=(\d) computed=(\d+) stored=(\d+) found=(\w+) ", line)
            if match:
                searches[int(match.group(1))] = (int(match.group(2)), int(match.group(3)), match.group(4))
        if sorted(searches) != [1, 2]:
            failures.append("no 'LIST_MAPS identity_search' lines of passes 1 and 2")
        else:
            if searches[1][0] + searches[1][1] == 0:
                failures.append("the first identity search computed no map's END identity")
            if searches[2][0] != 0 or searches[2][1] != 0:
                failures.append(f"the second identity search computed {searches[2][0]} END identities and took "
                                f"{searches[2][1]} kept ones, none of the maps changed (card 1195)")
            if searches[1][2] != "no" or searches[2][2] != "no":
                failures.append("the identity search found a map for an identity no map has")
        if os.path.exists(os.path.join(maps, "MapCache.ini")):
            failures.append("-listMaps wrote MapCache.ini into the user data folder")
        if failures:
            for failure in failures:
                print("FAIL  " + failure)
            stderr = result.stderr.decode("utf-8", "replace").splitlines()
            print("-- last stderr lines:\n" + "\n".join(stderr[-30:]))
            return 1
        print("PASS  -listMaps lists the user's map under Unofficial and rejects the two bad files and the editor's test copy;"
              " the second identity search computes no END identity")
        return 0
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
