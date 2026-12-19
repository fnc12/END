#!/usr/bin/env python3
"""Build the END test maps from the game's own maps, at run time (nothing from the game is committed).

    make_test_maps.py <Zero Hour data dir> <end-editor-cli> <maps dir> [<recipes.json>] [<name> ...]

Each recipe of recipes.json (default Tests/replays/generated-maps.json) names a stock map of the
game's MapsZH.big, a setup for add_map_scripts.py (EA scripts and areas), an optional map.str and
END trigger sets in the text form (one set: the files after the first are appended to it without
their "etg 1" line). The map is written as <maps dir>/<name>/<name>.endmap, the folder a
user map lives in (-testMap takes that path), and a replay recorded on it
finds it again. With names given, only those recipes are built; without, every
recipe the replays need (not those with "replays": false). The result depends only on the game
data and the repository: every platform makes the same file (END-TRIGGERS-DESIGN.md 7.3), which is
what the replay CI needs (.github/workflows/replay-tests-crossplatform.yml). Exit code 0 when every
map was built.
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
# One end-editor-cli --end-map run packs one test map (seconds); a hung one fails the step instead of holding it.
END_MAP_TIMEOUT_SECONDS = 300
sys.path.insert(0, HERE)

import add_map_scripts  # noqa: E402  (next to this file; python -I does not add its folder)


def build(recipe, zh_data, cli, maps_dir, work):
    name = recipe["name"]
    source_dir = os.path.join(work, name)
    os.makedirs(source_dir)
    stock = os.path.join(work, name + ".stock.map")
    add_map_scripts.extract(os.path.join(zh_data, "MapsZH.big"), recipe["stock"], stock)
    source = os.path.join(source_dir, name + ".map")
    with open(os.path.join(REPO, recipe["setup"]), encoding="utf-8") as setup:
        add_map_scripts.add_scripts(stock, source, json.load(setup))
    if recipe.get("strings"):
        shutil.copyfile(os.path.join(REPO, recipe["strings"]), os.path.join(source_dir, "map.str"))
    out_dir = os.path.join(maps_dir, name)
    os.makedirs(out_dir, exist_ok=True)
    out = os.path.join(out_dir, name + ".endmap")
    triggers = os.path.join(work, name + ".etg")
    with open(triggers, "w", encoding="utf-8", newline="\n") as combined:
        for index, path in enumerate(recipe["triggers"]):
            with open(os.path.join(REPO, path), encoding="utf-8") as part:
                lines = part.read().split("\n")
            combined.write("\n".join(lines if index == 0 else [""] + lines[1:]))
    command = [cli, "--end-map", source, triggers, out]
    try:
        subprocess.run(command, check=True, timeout=END_MAP_TIMEOUT_SECONDS)
    except subprocess.TimeoutExpired:
        # The same line as scripts/ci/run-with-timeout.sh (subprocess.run has killed the editor).
        sys.stderr.write("TIMEOUT: %s after %d s\n" % (" ".join(command), END_MAP_TIMEOUT_SECONDS))
        raise SystemExit(124)
    print("made %s" % out)


def main(argv):
    if len(argv) < 4:
        sys.stderr.write(__doc__)
        return 2
    zh_data, cli, maps_dir = argv[1], os.path.abspath(argv[2]), os.path.abspath(argv[3])
    rest = argv[4:]
    recipes_path = os.path.join(REPO, "Tests", "replays", "generated-maps.json")
    if rest and rest[0].endswith(".json"):
        recipes_path, rest = rest[0], rest[1:]
    with open(recipes_path, encoding="utf-8") as recipes_file:
        recipes = [r for r in json.load(recipes_file) if r["name"] in rest or (not rest and r.get("replays", True))]
    if not recipes:
        sys.stderr.write("no recipe for %s\n" % " ".join(rest))
        return 2
    work = tempfile.mkdtemp(prefix="end-test-maps-")
    try:
        for recipe in recipes:
            build(recipe, zh_data, cli, maps_dir, work)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
