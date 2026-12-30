#!/usr/bin/env bash
# Headless test (macOS) of END's tech shipyard and its four ships (docs/WORKDIR/planning/END-SHIPYARD-DESIGN.md).
#
# Usage:
#   ./scripts/qa/maps/run-shipyard-tests-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# 1. shipyard/build_test_map.py makes the test map with the END Editor's agent commands (a strait between two shores,
#    four EndTechShipyard of shipyard/map.ini, two on each shore, the waypoint RallyEast in the strait).
# 2. For each run of shipyard/runs.json, add_map_scripts.py adds its EA scripts and the map goes into a throwaway
#    profile's user Maps folder with map.ini and map.str; the game plays it headless (seed 1, one AI opponent,
#    -testMapListObjects of the shipyard and the ships) and the TEST_MAP lines are checked:
#    - ShipyardUSA: a gunboat, a transport and a battleship built at W1 and W2 sailed across the strait to RallyEast
#      (over water, x > 1100), a tank boat built later waits at W2's natural rally point on the water; W1 captured by
#      player1 at 60 s, the four ships still player0's; W2's four build buttons ok (a Barracks, a War Factory and a
#      Strategy Center).
#    - ShipyardUSANoPower: the Power Plant killed after the gunboat was queued: W1 disabled and underpowered, W2 given
#      during the brownout too; no ship built.
#    - ShipyardGLA: no power at all, an Arms Dealer, no Barracks: W1 works (a gunboat on the water), the transport's
#      button lacks its prerequisite (no_prereq) and no transport is built.
#    - in every run above the neutral shipyards E1 and E2 stay the neutral player's.
#    - ShipyardShips: W1's rally point set on the water (as a click sets it, -testMapRallyPoint), five ships queued at
#      once (two gunboats and two tank boats in a row): all built, each paid its price, gathered at the rally point
#      on the water and at least 40 apart (none inside another).
#    - ShipyardClick: W1's five build buttons clicked (-testMapBuild, what a click sends: the producer selected, then
#      MSG_QUEUE_UNIT_CREATE with the button's template id): each ship paid its own price and the production queue
#      holds each with its price, build time and picture (owner, 07/12/2026: a clicked ship was free, no picture).
#    - every run: the shipyard and each ship have a select sound the game knows (owner, 07/12/2026: a silent shipyard);
#      each ship is drawn at a sane size (its model's length from the END Editor's model reader times the template's
#      scale): the battleship clearly longer than the gunboat (owner, 07/12/2026: a tiny battleship).
#    - every ship shows on the radar (minimap) (owner, 07/12/2026: the transport was not on it at all), and every ship
#      whose model has a house colour part takes its owner's colour (owner, 07/12/2026: the transport showed none).
#    - ShipyardBattleship: one click orders the battleship to attack player1's shipyard (-testMapAttack): it keeps
#      firing until the shipyard is destroyed, never more than 10 s between two shots (-testMapShots) (owner, 07/12/2026:
#      it fired once per order); every missile of its volleys comes down at the shipyard (-testMapProjectiles; owner,
#      11/12/2026: three missiles a shot, half of the Tomahawks missed; 14/12/2026: three a volley for the whole ship);
#      the destroyed shipyard's crane breaks apart, pieces flung from its place (owner, 15/12/2026: it hung over the rubble).
#    - ShipyardBattleshipRange: the battleship's gun reaches 1.5 times the stock Tomahawk's range (owner, 07/12/2026; it
#      reached the whole map): two ships held in place force-attack the shore's ground 10 inside and 10 beyond that
#      reach (measured from the edge of the ship's bounding circle, as the engine does); the first fires, the second not.
#    - ShipyardSink / ShipyardSunk: a gunboat and a battleship killed on the water sink (below the surface 6 s later)
#      and are gone 18 s after.
#    - ShipyardDeath: four ships killed, three on the water and a transport on land: each death flings wreck pieces
#      (the blast's OCL), the ones on the water sink, the transport on land stays on the ground, burning, until a second
#      blast 6 s later (owner, 15/12/2026: no explosion, a transport sank through a beach). The tank boat's gun starts
#      its shell at the deck's cannon (ShipyardUSA; owner, 15/12/2026: no shell seen).
#    - ShipyardVeterancy: a gunboat, a battleship and a tank boat sink unarmed transports of player1 on their own: each
#      becomes a veteran (owner, 15/12/2026: the ships never ranked up; the battleship's kills are its missiles').
#    - ShipyardHeroicHeal: each ship and its land unit at veteran, elite and heroic rank, damaged: an elite and a heroic
#      ship repair themselves as much as their land unit, a veteran one does not (owner, 30/12/2026: a heroic gunboat
#      did not heal).
#    - SkirmishMusic: EA's skirmish music scripts as the map loaded them: after a faction's last track the music
#      starts again from its first, the next track starts 3 s after one ends (owner, 15/12/2026: the music stopped for
#      good at 25:18, with long silences before).
#    - VoiceGroupMove: a move order as a click on the ground gives it, to two gunboats, a gunboat with a tank boat and
#      three land units: one move message and one move voice each (owner, 15/12/2026: two voices at once).
#    - LostUnitAnnounced: the supply drop's cargo plane, the A-10 strike and the carpet bomber are not announced as
#      "Unit lost" when they die, the units the player commands are (owner, 15/12/2026).
#    - ShipyardAI: the computer's ship teams of shipyard/ai_additions.py, no run scripts: the computer player (east)
#      captures a shipyard on its shore, builds gunboats and an invasion team; the infantry boards the transport, it
#      crosses the strait and drives up the west beach into player0's base, the infantry unloads there (no land path
#      between the shores: infantry of player1 in the west came by sea).
#    - before the runs: every model the shipyard draws on its land side lies inside its footprint, and its picture shows
#      only models it draws (owner, 15/12/2026: a guard tower outside the footprint was built over and taken for a
#      separate building to garrison); as rubble nothing stands over the hangar's rubble (owner, 15/12/2026: the whole
#      crane hung above it); every ship's build tooltip has EA's "Strong vs." / "Weak vs." lines and no "Needs a ..." line (owner,
#      15/12/2026).
#    The logic CRC of each run is written to logs/shipyard/crc.txt (the other platforms' runs are compared with it).
# Logs: logs/shipyard/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 300), KEEP_MAPS=<folder> to keep the made maps there (for the other platforms).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
HERE="${PROJECT_ROOT}/scripts/qa/maps/shipyard"
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
LOG_DIR="${PROJECT_ROOT}/logs/shipyard"
LISTED='EndTechShipyard;EndShipTransport;EndShipGunboat;EndShipTank;EndShipBattleship'

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}/crc.txt"

fail=0
pass() { echo "PASS  $1"; }
failed() { echo "FAIL  $1"; fail=$((fail + 1)); }
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then pass "$1"; else failed "$1"; fi
}

"${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-900}" python3 -I "${HERE}/build_test_map.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${PROFILE}/made" > "${LOG_DIR}/build.log" 2>&1
check "the test map made with the editor's agent commands" "$([[ -f "${PROFILE}/made/ShipyardTest.map" ]]; echo $?)"
[[ -f "${PROFILE}/made/ShipyardTest.map" ]] || { cat "${LOG_DIR}/build.log"; exit "${fail}"; }

# The length of each ship's and the shipyard's model (x extent, the long side of a ship), from the END Editor's model
# reader: the ship's source unit (its ObjectReskin line in map.ini) and the hangar, for the size checks.
# The house colour flag is END's own model, in the app's generalsx.big (built from assets/generalsx-big): read from there.
mkdir -p "${PROFILE}/end-data"
ln -s "${APP}/Contents/Resources/generalsx.big" "${PROFILE}/end-data/generalsx.big"
"${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-600}" python3 -I - "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${HERE}/map.ini" "${PROFILE}/models.json" "${PROFILE}/editor.sqlite" "${PROFILE}/end-data" > "${LOG_DIR}/models.log" 2>&1 <<'PYTHON'
import json, re, subprocess, sys
cli, zh, base, ini, out, db, end_data = sys.argv[1:]
sources = dict(re.findall(r"^ObjectReskin (\w+) (\w+)", open(ini).read(), re.M))
lengths = {}
house = {}
for template, request in list(sources.items()) + [("EndTechShipyard", None)]:
    arguments = [cli, zh, "--base", base, "--db", db] + (["--object", request] if request else ["--model", "CBHANGR03"])
    text = subprocess.run(arguments, capture_output=True, text=True).stdout
    row = text.split("-- model\n", 1)[1].splitlines()[0].split(" | ")
    lengths[template] = float(row[11]) - float(row[8])
    # The model's parts that take the house colour (a HOUSECOLOR mesh or a ZHC texture: the parts' 7th column).
    parts = text.split("-- parts\n", 1)[1].split("\n-- ", 1)[0].splitlines()
    house[template] = len([part for part in parts if part.split(" | ")[6].strip() not in ("", "0")])
    print(template, request, row[0], lengths[template], "house colour parts", house[template])
text = subprocess.run([cli, end_data, "--base", zh, "--db", db + "-flag", "--model", "EndHouseFlag"], capture_output=True, text=True).stdout
parts = text.split("-- parts\n", 1)[1].split("\n-- ", 1)[0].splitlines() if "-- parts\n" in text else []
house["EndHouseFlag"] = len([part for part in parts if len(part.split(" | ")) > 6 and part.split(" | ")[6].strip() not in ("", "0")])
print("EndHouseFlag house colour parts", house["EndHouseFlag"])
json.dump(lengths, open(out, "w"))
json.dump(house, open(out.replace(".json", "-house.json"), "w"))
PYTHON
check "the models' lengths read (the size checks)" "$([[ -s "${PROFILE}/models.json" ]]; echo $?)"
export MODELS="${PROFILE}/models.json"

# Every model the shipyard draws on its land side lies inside its footprint (owner, 15/12/2026: the guard tower CBTower2
# at (-50, -110) stood outside it, players built over it and took it for a separate building to garrison). Each Draw
# module's models (every condition state) are read with the END Editor's model reader and moved by the module's Offset;
# a model whose box reaches past the footprint's sea edge (x > -GeometryMajorRadius) into the land must stay within the
# footprint, give or take OVERHANG (the hangar's own roof overhangs the box by 4). Only the intact model of each module
# (its first ConditionState, NONE or the default): the damaged and rubble models carry scattered debris wider than any
# building, as EA's do. The picture (ModelCameo) shows the same models: none that the object does not draw.
"${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-600}" python3 -I - "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${HERE}/map.ini" "${PROFILE}/footprint.sqlite" > "${LOG_DIR}/footprint.log" 2>&1 <<'PYTHON'
import re, subprocess, sys
cli, zh, base, ini, db = sys.argv[1:]
OVERHANG = 5.0
text = open(ini, encoding="utf-8").read()
body = text.split("\nObject EndTechShipyard\n", 1)[1].split("\nEnd\n", 1)[0]
major = float(re.search(r"GeometryMajorRadius = ([\d.]+)", body).group(1))
minor = float(re.search(r"GeometryMinorRadius = ([\d.]+)", body).group(1))
drawn = set()
bad = []
for module in re.split(r"\n  AddModule\n", body)[1:]:
    if "Draw = W3DModelDraw" not in module:
        continue
    tag = re.search(r"Draw = W3DModelDraw (\w+)", module).group(1)
    offset = re.search(r"Offset = X:(\S+) Y:(\S+) Z:(\S+)", module)
    dx, dy = (float(offset.group(1)), float(offset.group(2))) if offset else (0.0, 0.0)
    models = re.findall(r"^\s+Model = (\w+)", module, re.M)
    drawn.update((model, dx, dy) for model in models)
    for model in models[:1]:
        out = subprocess.run([cli, zh, "--base", base, "--db", db, "--model", model], capture_output=True, text=True).stdout
        row = out.split("-- model\n", 1)[1].splitlines()[0].split(" | ")
        x0, y0, x1, y1 = float(row[8]) + dx, float(row[9]) + dy, float(row[11]) + dx, float(row[12]) + dy
        land = x1 > -major
        inside = x0 >= -major - OVERHANG and x1 <= major + OVERHANG and y0 >= -minor - OVERHANG and y1 <= minor + OVERHANG
        print("%s %s box x %.1f..%.1f y %.1f..%.1f land=%s inside=%s" % (tag, model, x0, x1, y0, y1, land, inside))
        if land and not inside:
            bad.append("%s %s" % (tag, model))
for cameo in ("EndTechShipyardButton", "EndTechShipyardPortrait"):
    block = text.split("\nModelCameo %s\n" % cameo, 1)[1].split("\nEnd\n", 1)[0]
    for model, x, y in re.findall(r"^\s+Model = (\w+)(?: X:(\S+) Y:(\S+))?", block, re.M):
        if (model, float(x or 0), float(y or 0)) not in drawn:
            bad.append("%s shows %s at (%s, %s), which the shipyard does not draw there" % (cameo, model, x or 0, y or 0))
print("outside the footprint on land:", bad if bad else "none")
sys.exit(1 if bad else 0)
PYTHON
footprint=$?
sed "s/^/  footprint: /" "${LOG_DIR}/footprint.log"
check "every shipyard model on the land side lies inside its footprint, the picture shows only what it draws" "${footprint}"

# Destroyed, the shipyard looks like EA's buildings: its rubble and nothing standing over it (owner, 15/12/2026: the
# hangar's rubble lay flat while the whole crane hung above it). For each Draw module, the model the RUBBLE state shows
# (its ConditionState = RUBBLE, else the default one, as the game picks the closest state), read with the END Editor's
# model reader and raised by the module's Offset: its top no higher than the hangar's rubble (EA's CBHANGR03_R) and
# RUBBLE_MARGIN; no model or None passes.
"${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-600}" python3 -I - "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${HERE}/map.ini" "${PROFILE}/rubble.sqlite" > "${LOG_DIR}/rubble.log" 2>&1 <<'PYTHON'
import re, subprocess, sys
cli, zh, base, ini, db = sys.argv[1:]
RUBBLE_MARGIN = 5.0
text = open(ini, encoding="utf-8").read()
body = text.split("\nObject EndTechShipyard\n", 1)[1].split("\nEnd\n", 1)[0]
def top(model):
    out = subprocess.run([cli, zh, "--base", base, "--db", db, "--model", model], capture_output=True, text=True).stdout
    return float(out.split("-- model\n", 1)[1].splitlines()[0].split(" | ")[13])
shown = {}
for module in re.split(r"\n  AddModule\n", body)[1:]:
    if "Draw = W3DModelDraw" not in module:
        continue
    tag = re.search(r"Draw = W3DModelDraw (\w+)", module).group(1)
    offset = re.search(r"Offset = X:\S+ Y:\S+ Z:(\S+)", module)
    states = re.findall(r"^\s+(DefaultConditionState|ConditionState = ([A-Z ]+?))\s*(?:;.*)?\n\s+Model = (\w+)", module, re.M)
    rubble = [model for _, flags, model in states if flags.split() == ["RUBBLE"]]
    default = [model for whole, flags, model in states if whole == "DefaultConditionState" or flags.split() == ["NONE"]]
    shown[tag] = ((rubble or default or ["None"])[0], float(offset.group(1)) if offset else 0.0)
limit = top("CBHANGR03_R") + RUBBLE_MARGIN
bad = []
for tag, (model, z) in shown.items():
    height = None if model.lower() == "none" else top(model) + z
    print("%s as rubble: %s, top %s" % (tag, model, "-" if height is None else "%.1f" % height))
    if height is not None and height > limit:
        bad.append("%s %s (top %.1f)" % (tag, model, height))
print("standing over the rubble (higher than %.1f):" % limit, bad if bad else "none")
sys.exit(1 if bad else 0)
PYTHON
rubble=$?
sed "s/^/  rubble: /" "${LOG_DIR}/rubble.log"
check "the destroyed shipyard is rubble with nothing standing over it (no crane, searchlight, flag or spawn marker)" "${rubble}"

# Every ship's build tooltip says what it is strong and weak against, in EA's form (owner, 15/12/2026: the gunboat's
# lacked it): after its description a blank line, then "Strong vs. ..." (an armed ship) and "Weak vs. ..." lines, as
# EA's own tooltips (CONTROLBAR:ToolTipChinaBuildGattlingTank "Strong vs. infantry, aircraft \n Weak vs. tanks"). The text
# is map.str's as the game reads it (its escapes: \n a line break). No line says what the ship needs (owner, 15/12/2026:
# "Needs a War Factory" repeated the game's own "Requires: War Factory or Arms Dealer" line under an unmet requirement).
python3 -I - "${HERE}/map.ini" "${HERE}/map.str" > "${LOG_DIR}/tooltips.log" 2>&1 <<'PYTHON'
import re, sys
ini, strings = sys.argv[1:]
text = open(ini, encoding="utf-8").read()
labels = dict(re.findall(r'^(MAP:\w+)\n"(.*)"\nEND', open(strings, encoding="utf-8").read(), re.M))
command_set = text.split("\nCommandSet EndTechShipyardCommandSet\n", 1)[1].split("\nEnd\n", 1)[0]
bad = []
for button in re.findall(r"= (Command_ConstructEndShip\w+)", command_set):
    block = text.split("\nCommandButton %s\n" % button, 1)[1].split("\nEnd\n", 1)[0]
    unit = re.search(r"Object = (\w+)", block).group(1)
    label = re.search(r"DescriptLabel = (\S+)", block).group(1)
    lines = [line.strip() for line in labels.get(label, "").replace("\\n", "\n").split("\n")]
    armed = "Weapon = " in text.split("\nObject %s\n" % unit, 1)[1].split("\nEnd\n\n", 1)[0]
    blank = lines.index("") if "" in lines else len(lines)
    after = lines[blank + 1:]
    strong = [line for line in after if line.startswith("Strong vs. ")]
    weak = [line for line in after if line.startswith("Weak vs. ")]
    needs = [line for line in lines if re.match(r"(Needs|Requires|Required)\b", line, re.I) or "Needs a" in line]
    ok = bool(lines[0]) and len(weak) == 1 and len(strong) == (1 if armed else len(strong)) and (strong or not armed) \
        and not needs
    print("%s %s (%s): %s" % ("ok " if ok else "BAD", unit, "armed" if armed else "unarmed", lines))
    if not ok:
        bad.append(unit)
sys.exit(1 if bad else 0)
PYTHON
tooltips=$?
sed "s/^/  tooltips: /" "${LOG_DIR}/tooltips.log"
check "every ship's build tooltip has EA's \"Strong vs.\" / \"Weak vs.\" lines and no \"Needs a ...\" line (owner, 15/12/2026: the gunboat's had none; the game says \"Requires:\")" "${tooltips}"

# The lines of one run: name, faction, frames[, spec of add_map_scripts.py (default: the run's scripts in runs.json)
# [, more templates to list[, more game arguments]]].
play() {
    local name="$1" faction="$2" frames="$3" spec="${4:-}" listed="${LISTED}${5:+;$5}"
    local -a extra=()
    [[ -n "${6:-}" ]] && read -r -a extra <<< "$6"
    mkdir -p "${USER_MAPS}/${name}"
    if [[ -n "${spec}" ]]; then
        cp "${spec}" "${PROFILE}/${name}.json" || exit 100
    else
        python3 -I -c 'import json, sys; run = [r for r in json.load(open(sys.argv[1]))["runs"] if r["name"] == sys.argv[2]][0]; json.dump({"scripts": run["scripts"], "objects": run.get("objects", [])}, open(sys.argv[3], "w"))' \
            "${HERE}/runs.json" "${name}" "${PROFILE}/${name}.json" || exit 100
    fi
    python3 -I "${TOOL}" "${PROFILE}/made/ShipyardTest.map" "${USER_MAPS}/${name}/${name}.map" "${PROFILE}/${name}.json" || exit 100
    cp "${PROFILE}/made/map.ini" "${PROFILE}/made/map.str" "${USER_MAPS}/${name}/"
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${USER_MAPS}/${name}/${name}.map" \
          -testMapFrames "${frames}" -testMapSeed 1 -testMapFaction "${faction}" -testMapAI 1 \
          -testMapListObjects "${listed}" ${extra[@]+"${extra[@]}"} ) > "${LOG_DIR}/${name}.log" 2>&1
    echo "exit $?" >> "${LOG_DIR}/${name}.log"
    grep -a -E "^TEST_MAP (ok|error|logic_crc|list_object)" "${LOG_DIR}/${name}.log" | sed "s/^/  ${name}: /"
    echo "${name} $(grep -a -o -E '^TEST_MAP logic_crc frame=[0-9]+ crc=[0-9A-F]+' "${LOG_DIR}/${name}.log" | sed 's/^TEST_MAP logic_crc //')" >> "${LOG_DIR}/crc.txt"
    check "${name}: the map ran ${frames} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${frames} " "${LOG_DIR}/${name}.log"; echo $?)"
}

# Checks on the TEST_MAP lines of a run with a Python expression over `objects` (list_object lines as dicts, numbers as
# floats) and `buttons` ({(object name, button): (prerequisites, can_make)}).
expect() {  # run, description, expression
    local result
    result="$(python3 -I -c '
import json, os, re, sys
objects, buttons, names, money, rally, templates, production, images = [], {}, {}, {}, {}, {}, [], {}
models = json.load(open(os.environ["MODELS"])) if os.environ.get("MODELS") else {}
house_parts = json.load(open(os.environ["MODELS"].replace(".json", "-house.json"))) if os.environ.get("MODELS") else {}
shots, attacks, ground_attacks = [], [], []
announced = {}  # template -> "yes" or "no": the TEST_MAP lost_unit_announced lines (whether its death says "Unit lost")
projectile_ends = []  # the TEST_MAP projectile_end lines (-testMapProjectiles): where each projectile came down
cameos = {}  # image name -> the TEST_MAP model_cameo line
texts = []  # the TEST_MAP list_text lines: each text the player reads about a listed object, found or not
tracks = []  # the TEST_MAP track_object lines (-testMapTrackObjects): where each listed object was, frame by frame
launches = []  # the TEST_MAP launch lines: where each weapon of a listed object starts its projectile, relative to it
moves = []  # the TEST_MAP move lines (-testMapMove): each move order and the move messages it added to the stream
voices = []  # the TEST_MAP audio lines of unit voices (-testMapAudioLog): each voice an order asked to play
music_after_track = []  # the TEST_MAP music_after_track lines (-testMapMusicScripts): a music script run when a track ends
music_on_timer = []  # the TEST_MAP music_on_timer lines: the counter value each restart clause of a track script waits for
SHIPYARD = ("EndTechShipyard", "EndShipGunboat", "EndShipTransport", "EndShipBattleship", "EndShipTank")
SHIPS = SHIPYARD[1:]
BORROWED = {"SUbattlebus", "SNGatlingTank", "SACLeopard", "SABattleship", "SAcarrier"}  # the pictures of other units used before
for line in open(sys.argv[1], encoding="latin-1"):
    if line.startswith("TEST_MAP player "):
        fields = dict(re.findall(r"(\w+)=(\x27[^\x27]*\x27|\S+)", line[len("TEST_MAP player "):]))
        money[fields["name"].strip("\x27")] = int(fields["money"])
    elif line.startswith("TEST_MAP rally_point "):
        rally = dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP rally_point "):]))
    elif line.startswith("TEST_MAP list_object "):
        fields = dict(re.findall(r"(\w+)=(\x27[^\x27]*\x27|\S+)", line[len("TEST_MAP list_object "):]))
        fields = {k: v.strip("\x27") for k, v in fields.items()}
        for key in ("x", "y", "z"):
            fields[key] = float(fields[key])
        objects.append(fields)
        names[fields["id"]] = fields["name"]
    elif line.startswith("TEST_MAP list_template "):
        fields = dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP list_template "):]))
        templates[fields["template"]] = fields
    elif line.startswith("TEST_MAP shot "):
        shots.append(dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP shot "):])))
    elif line.startswith("TEST_MAP lost_unit_announced "):
        words = line.split()
        announced[words[3].split("=", 1)[1]] = words[4]
    elif line.startswith("TEST_MAP projectile_end "):
        projectile_ends.append(dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP projectile_end "):])))
    elif line.startswith("TEST_MAP attack "):
        attacks.append(dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP attack "):])))
    elif line.startswith("TEST_MAP attack_ground "):
        ground_attacks.append(dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP attack_ground "):])))
    elif line.startswith("TEST_MAP model_cameo "):
        fields = dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP model_cameo "):]))
        cameos[fields["image"]] = fields
    elif line.startswith("TEST_MAP track_object "):
        fields = dict(re.findall(r"(\w+)=(\x27[^\x27]*\x27|\S+)", line[len("TEST_MAP track_object "):]))
        for key in ("x", "y", "z", "ground_z", "water_z"):
            fields[key] = float(fields[key])
        fields["frame"] = int(fields["frame"])
        tracks.append(fields)
    elif line.startswith("TEST_MAP move "):
        moves.append(dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP move "):])))
    elif line.startswith("TEST_MAP audio ") and " voice=yes" in line:
        voices.append(dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP audio "):])))
    elif line.startswith("TEST_MAP music_after_track "):
        music_after_track.append(dict(re.findall(r"(\w+)=(\x27[^\x27]*\x27|\S+)", line[len("TEST_MAP music_after_track "):])))
    elif line.startswith("TEST_MAP music_on_timer "):
        music_on_timer.append(dict(re.findall(r"(\w+)=(\x27[^\x27]*\x27|\S+)", line[len("TEST_MAP music_on_timer "):])))
    elif line.startswith("TEST_MAP launch "):
        launches.append(dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP launch "):])))
    elif line.startswith("TEST_MAP list_text "):
        texts.append(dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP list_text "):])))
    elif line.startswith("TEST_MAP list_production "):
        production.append(dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP list_production "):])))
    elif line.startswith("TEST_MAP list_button "):
        fields = dict(re.findall(r"(\w+)=(\S+)", line))
        buttons[(names.get(fields["object"], fields["object"]), fields["builds"])] = (fields["prerequisites"], fields["can_make"])
        images[(names.get(fields["object"], fields["object"]), fields["builds"])] = fields.get("image", "none")
def length(template):  # how long the template is drawn: the length of its model (models.json) times its Scale squared
    # (the game scales a model twice: W3DAssetManager::Create_Render_Obj makes it at that scale, W3DModelDraw::doDrawModule
    # scales its transform again; seen on screen: at Scale 0.5 the battleship was drawn shorter than the PT boat)
    return models[template] * float(templates[template]["scale"]) ** 2
def of(template, player=None):
    return [o for o in objects if o["template"] == template and (player is None or o["player_name"] == player)]
def named(name):
    return [o for o in objects if o["name"] == name][0]
def healed(name):  # ShipyardHeroicHeal: the health an object won back after its 150 damage
    return round(float(named(name)["health"]) - (float(named(name)["max_health"]) - 150), 1)
def shot_frames(name):  # the frames the named object fired on (any weapon slot), in order
    ids = [o["id"] for o in objects if o["name"] == name]
    return sorted({int(shot["frame"]) for shot in shots if shot["object"] in ids})
def longest_pause(frames):
    return max((b - a for a, b in zip(frames, frames[1:])), default=0)
def house_colored(template):  # every Draw module of the template takes the colour of its owner (house_color=tag:yes,...)
    return all(entry.endswith(":yes") for entry in templates[template]["house_color"].split(","))
def pictures():  # the button images and portraits of the shipyard and the ships, and the image of every shipyard build button
    return {templates[t][kind] for t in SHIPYARD for kind in ("button_image", "portrait")} | set(images.values())
def drawn(image):  # a picture drawn from models at its size, without warnings, a model on at least a quarter of it
    cameo = cameos.get(image)
    if cameo is None:
        return False
    width, height = (int(v) for v in cameo["size"].split("x"))
    return cameo["picture"] == cameo["size"] and cameo["warnings"] == "0" and int(cameo["model_pixels"]) >= width * height // 4
def earlier_cameos(run):  # the model_cameo lines of an earlier run of this script
    found = {}
    for line in open(os.path.join(os.path.dirname(sys.argv[1]), run + ".log"), encoding="latin-1"):
        if line.startswith("TEST_MAP model_cameo "):
            fields = dict(re.findall(r"(\w+)=(\S+)", line[len("TEST_MAP model_cameo "):]))
            found[fields["image"]] = fields
    return found
def flagged(template):  # the house colour flag drawn on the template, taking the colour of its owner
    return ("moduletag_endhouseflag:endhouseflag" in templates[template]["draw_models"].lower().split(",")
            and "ModuleTag_EndHouseFlag:yes" in templates[template]["house_color"].split(","))
def ranges(template):  # the AttackRange of each weapon of the template (list_template weapons=slot:name:range,...)
    return [float(entry.split(":")[2]) for entry in templates[template]["weapons"].split(",")]
def reach_gap(name):  # how far beyond (+) or inside (-) the range of its weapon the ground attack of the named object lies,
    # measured as Weapon::isWithinAttackRange does: from the edge of the bounding circle of the object (2D)
    shooter = named(name)
    order = [a for a in ground_attacks if a["object"] == shooter["id"]][0]
    distance = ((float(order["x"]) - shooter["x"]) ** 2 + (float(order["y"]) - shooter["y"]) ** 2) ** 0.5
    return distance - float(shooter["radius"]) - max(ranges(shooter["template"]))
def ground_attack(name):  # what the cursor showed for the force attack on the ground of the named object
    return [a for a in ground_attacks if a["object"] == named(name)["id"]][0]["can_attack"]
def closest(templates):  # the smallest distance between two objects of these templates
    ships = [o for o in objects if o["template"] in templates]
    return min(((a["x"] - b["x"]) ** 2 + (a["y"] - b["y"]) ** 2) ** 0.5 for i, a in enumerate(ships) for b in ships[i + 1:])
def track(template, x, y, frame=None):  # the track lines of the object of the template first seen within 30 of x, y
    first = [l for l in tracks if l["template"] == template and abs(l["x"] - x) < 30 and abs(l["y"] - y) < 30]
    lines = [l for l in tracks if first and l["id"] == first[0]["id"]]
    return [l for l in lines if l["frame"] == frame] if frame is not None else lines
def crane_pieces(name):  # the wreck pieces (GenericDebris) first seen within 30 of the crane of the named shipyard (its
    # Draw module ModuleTag_Crane, X:-90 in the space of the shipyard): flung from where the crane stood
    import math
    yard = named(name)
    angle = float(yard["exact"].split(",")[3])
    cx, cy = yard["x"] - 90 * math.cos(angle), yard["y"] - 90 * math.sin(angle)
    first = {}
    for l in tracks:
        if l["template"] == "GenericDebris" and l["id"] not in first:
            first[l["id"]] = l
    return {i for i, l in first.items() if abs(l["x"] - cx) < 30 and abs(l["y"] - cy) < 30}
def pieces(x, y, first, last):  # the wreck pieces (GenericDebris) seen within 60 of x, y from frame first to last
    return {l["id"] for l in tracks if l["template"] == "GenericDebris" and first <= l["frame"] <= last and abs(l["x"] - x) < 60 and abs(l["y"] - y) < 60}
print("yes" if eval(sys.argv[2]) else "no")
 ' "${LOG_DIR}/$1.log" "$3" "${INFANTRY:-}" 2>&1)"
    check "$1: $2" "$([[ "${result}" == yes ]]; echo $?)"
}

play ShipyardUSA FactionAmerica 2400
expect ShipyardUSA "a gunboat, a transport and a battleship of player0 crossed the strait to RallyEast, on the water" \
    'all(len(of(t, "player0")) == 1 and of(t)[0]["x"] > 1100 and of(t)[0]["over_water"] == "yes" for t in ("EndShipGunboat", "EndShipTransport", "EndShipBattleship"))'
expect ShipyardUSA "the tank boat built later waits at W2's natural rally point on the water (818, 850)" \
    'len(of("EndShipTank", "player0")) == 1 and abs(of("EndShipTank")[0]["x"] - 818) < 60 and abs(of("EndShipTank")[0]["y"] - 850) < 60 and of("EndShipTank")[0]["over_water"] == "yes"'
expect ShipyardUSA "W1 captured by player1, W2 still player0's, E1 and E2 neutral" \
    'named("ShipyardW1")["player_name"] == "player1" and named("ShipyardW2")["player_name"] == "player0" and named("ShipyardE1")["player"] == "0" and named("ShipyardE2")["player"] == "0"'
expect ShipyardUSA "the ships stay player0's after the capture" \
    'len([o for o in objects if o["template"].startswith("EndShip") and o["player_name"] != "player0"]) == 0'
expect ShipyardUSA "W2's buttons with a Barracks, a War Factory and a Strategy Center: all four can be built" \
    'all(buttons[("ShipyardW2", t)] == ("yes", "ok") for t in ("EndShipTransport", "EndShipGunboat", "EndShipTank", "EndShipBattleship"))'
# The owner's playtest of 08/12/2026: the shipyard's hover tooltip showed "MISSING": the map's INI (DisplayName) was read
# before the map's strings. Every text of the shipyard and the ships: the name the hover tooltip and the selection show,
# each button's text and tooltip, found in the game's or the map's strings.
expect ShipyardUSA "the shipyard's and every ship's name, buttons and tooltips found in the strings (owner, 08/12/2026: MISSING)" \
    'all(any(t["template"] == template and t["field"] == "display_name" for t in texts) for template in SHIPYARD) and len([t for t in texts if t["template"] == "EndTechShipyard" and t["field"].endswith(":description")]) >= 4 and all(t["found"] == "yes" for t in texts)'
expect ShipyardUSA "the shipyards work with power (not disabled)" \
    'all(o["disabled"] == "no" for o in of("EndTechShipyard"))'
expect ShipyardUSA "the shipyard has a select sound the game knows (owner, 07/12/2026: silent)" \
    'templates["EndTechShipyard"]["voice_select"] != "-" and templates["EndTechShipyard"]["voice_select_event"] == "yes"'
expect ShipyardUSA "each ship has a select sound the game knows (its analog's voices)" \
    'all(templates[t]["voice_select"] != "-" and templates[t]["voice_select_event"] == "yes" for t in ("EndShipGunboat", "EndShipTransport", "EndShipBattleship", "EndShipTank"))'
expect ShipyardUSA "every ship has its sight: vision and shroud clearing range above 0 (owner, 06/12/2026: the tank boat had none)" \
    'all(float(templates[t]["vision"]) > 0 and float(templates[t]["shroud_clearing"]) > 0 for t in ("EndShipGunboat", "EndShipTransport", "EndShipBattleship", "EndShipTank"))'
expect ShipyardUSA "the transport plays a sound when infantry enters and exits it, events the game knows (owner, 06/12/2026)" \
    'templates["EndShipTransport"]["sound_enter_event"] == "yes" and templates["EndShipTransport"]["sound_exit_event"] == "yes"'
expect ShipyardUSA "every build button of every shipyard has its picture (owner, 06/12/2026: pictures missing or changing)" \
    'len(images) == 16 and all(image != "none" for image in images.values()) and len({(builds, image) for (name, builds), image in images.items()}) == 4'
expect ShipyardUSA "the battleship is drawn clearly longer than the gunboat (at least 1.5 times; owner, 07/12/2026: tiny)" \
    'length("EndShipBattleship") >= 1.5 * length("EndShipGunboat")'
expect ShipyardUSA "every ship shows on the radar (owner, 07/12/2026: the transport was no dot on the minimap)" \
    'len([o for o in objects if o["template"].startswith("EndShip")]) == 4 and all(o["radar"] == "yes" for o in objects if o["template"].startswith("EndShip"))'
expect ShipyardUSA "every ship whose model has house colour parts takes its owner's colour (owner, 07/12/2026: the transport showed none)" \
    'house_parts["EndShipTransport"] > 0 and all(house_colored(t) for t in ("EndShipGunboat", "EndShipTransport", "EndShipBattleship", "EndShipTank") if house_parts[t] > 0)'
expect ShipyardUSA "the shipyard's and the ships' buttons and portraits are pictures drawn from their models, none another unit's (owner, 07/12/2026)" \
    'len(pictures()) == 10 and all(image in cameos for image in pictures()) and not {image.removesuffix("_L") for image in pictures()} & BORROWED'
expect ShipyardUSA "each picture is drawn: at its size, a model on at least a quarter of it, no warnings; the ten all differ" \
    'all(drawn(image) for image in pictures()) and len({cameos[image]["pixels_crc"] for image in pictures()}) == 10'
expect ShipyardUSA "each picture is kept in the user's cache folder (drawn, not read from it, in the first run)" \
    'all(cameos[image]["cached"] == "no" and os.path.isfile(cameos[image]["cache_file"]) for image in pictures())'
expect ShipyardUSA "every ship carries the house colour flag and it takes its owner's colour (owner, 07/12/2026: only the transport showed any)" \
    'house_parts["EndHouseFlag"] >= 2 and all(flagged(t) for t in SHIPS)'
expect ShipyardUSA "every ship is drawn between 30 and 300 long, the battleship longer than the shipyard's hangar" \
    'all(30 <= length(t) <= 300 for t in ("EndShipGunboat", "EndShipTransport", "EndShipBattleship", "EndShipTank")) and length("EndShipBattleship") > length("EndTechShipyard")'

# The owner's playtest of 15/12/2026, the tank boat: "it feels like there is no shell". EA's tugboat names no bone, so the
# Crusader's gun fired from the ship's origin inside the hull at the waterline, its flash and shell hidden. Its launch
# point is the model's CANNON bone now (the logic's own computation from the bone, Weapon::calcProjectileLaunchPosition).
expect ShipyardUSA "the tank boat's gun starts its shell at the deck's cannon, above the hull (8 to 14 up; owner, 15/12/2026: no shell seen)" \
    '(lambda lines: len(lines) == 1 and " projectile=GenericTankShell " in " %s " % " ".join("%s=%s" % kv for kv in lines[0].items()) and 8 <= float(lines[0]["offset"].split(",")[2]) <= 14)([l for l in launches if l["template"] == "EndShipTank"])'

play ShipyardUSANoPower FactionAmerica 1200
expect ShipyardUSANoPower "a later game reads the pictures from the cache, the same pictures (the same pixels)" \
    'len(cameos) == 10 and all(cameo["cached"] == "yes" and cameo["pixels_crc"] == earlier_cameos("ShipyardUSA")[image]["pixels_crc"] for image, cameo in cameos.items())'
expect ShipyardUSANoPower "W1 (the plant killed under it) and W2 (given during the brownout) are disabled and underpowered" \
    'all(named(n)["underpowered"] == "yes" and named(n)["player_name"] == "player0" for n in ("ShipyardW1", "ShipyardW2"))'
expect ShipyardUSANoPower "no ship built without power" \
    'not [o for o in objects if o["template"].startswith("EndShip")]'
expect ShipyardUSANoPower "the neutral shipyards are not disabled" \
    'named("ShipyardE1")["disabled"] == "no" and named("ShipyardE2")["disabled"] == "no"'

play ShipyardGLA FactionGLA 1200
expect ShipyardGLA "W1 works for GLA without power: not disabled, a gunboat of player0 on the water" \
    'named("ShipyardW1")["disabled"] == "no" and len(of("EndShipGunboat", "player0")) == 1 and of("EndShipGunboat")[0]["over_water"] == "yes"'
expect ShipyardGLA "no Barracks: the transport's button lacks its prerequisite and no transport is built" \
    'buttons[("ShipyardW1", "EndShipTransport")] == ("no", "no_prereq") and not of("EndShipTransport")'
expect ShipyardGLA "with an Arms Dealer: gunboat and tank boat ok; no Palace: battleship no_prereq" \
    'buttons[("ShipyardW1", "EndShipGunboat")] == ("yes", "ok") and buttons[("ShipyardW1", "EndShipTank")] == ("yes", "ok") and buttons[("ShipyardW1", "EndShipBattleship")] == ("no", "no_prereq")'

SHIPS='("EndShipGunboat", "EndShipTank", "EndShipBattleship", "EndShipTransport")'
play ShipyardShips FactionAmerica 4200 "" "" "-testMapRallyPoint ShipyardW1,1000,450,30"
expect ShipyardShips "W1's rally point set on the water (1000, 450): a ship's path reaches it" \
    'rally.get("set") == "yes" and float(rally["x"]) == 1000.0 and float(rally["y"]) == 450.0'
expect ShipyardShips "two gunboats and two tank boats queued in a row: all five ships built" \
    'len(of("EndShipGunboat", "player0")) == 2 and len(of("EndShipTank", "player0")) == 2 and len(of("EndShipBattleship", "player0")) == 1'
expect ShipyardShips "each ship paid its own price: 10000 - 3000 - 2 x 800 - 2 x 900 = 3600 left" \
    'money["player0"] == 3600'
# Within 200: the battleship (192 long since 07/12/2026) stops on the point and the four boats round it; since ships get
# a hierarchical path (14/12/2026) they come by other lines and one gunboat stops 157 from it (was 110).
expect ShipyardShips "the ships gathered at the rally point on the water (within 200 of it)" \
    'all(o["over_water"] == "yes" and ((o["x"] - 1000) ** 2 + (o["y"] - 450) ** 2) ** 0.5 < 200 for o in objects if o["template"] in '"${SHIPS}"')'
expect ShipyardShips "no two ships inside each other: at least 40 apart (the pathfinder keeps up to 5 x 5 cells free)" \
    'closest('"${SHIPS}"') >= 40'

CLICKS="ShipyardW1,Command_ConstructEndShipTransport,60;ShipyardW1,Command_ConstructEndShipGunboat,60;ShipyardW1,Command_ConstructEndShipGunboat,60;ShipyardW1,Command_ConstructEndShipTank,60;ShipyardW1,Command_ConstructEndShipBattleship,60"
play ShipyardClick FactionAmerica 120 "" "" "-testMapBuild ${CLICKS}"
expect ShipyardClick "five ships ordered by clicks, each paid its price: 10000 - 1000 - 2 x 800 - 900 - 3000 = 3500 left" \
    'money["player0"] == 3500'
expect ShipyardClick "the production queue holds the five, in order, with their prices and build times (30 frames a second)" \
    '[(p["builds"], int(p["cost"]), int(p["frames"])) for p in production] == [("EndShipTransport", 1000, 450), ("EndShipGunboat", 800, 300), ("EndShipGunboat", 800, 300), ("EndShipTank", 900, 300), ("EndShipBattleship", 3000, 600)]'
expect ShipyardClick "each entry of the queue has its picture (the button image)" \
    'len(production) == 5 and all(p["image"] != "none" for p in production)'

# The owner's playtest of 07/12/2026: one click on a target and the battleship fired once (its clip of 3 at once, then 25 s
# of reload). Ordered once, it keeps firing at the target, never pausing more than 10 s, as artillery does.
play ShipyardBattleship FactionAmerica 1860 "" "GenericDebris" "-testMapAttack Gun,ShipyardE1,60 -testMapShots EndShipBattleship -testMapProjectiles EndBattleshipMissile -testMapTrackObjects 6"
expect ShipyardBattleship "one click on player1's shipyard: the attack is possible (what the cursor shows)" \
    'len(attacks) == 1 and attacks[0]["can_attack"].startswith("possible")'
expect ShipyardBattleship "it keeps firing after the one order: 6 shots or more, never more than 10 s between two" \
    'len(shot_frames("Gun")) >= 6 and longest_pause(shot_frames("Gun")) <= 300'
expect ShipyardBattleship "until the target is destroyed (the shipyard's rubble)" \
    'float(named("ShipyardE1")["health"]) == 0.0'
# The owner's playtest of 15/12/2026: the destroyed shipyard's crane hung whole over the rubble. It breaks apart now, as
# EA's own crane does when it dies: pieces flung from where it stood (OCL_EndShipyardCraneCollapse; before: none there).
expect ShipyardBattleship "the destroyed shipyard's crane breaks apart: 6 or more pieces flung from where it stood" \
    'len(crane_pieces("ShipyardE1")) >= 6'
# The owner's decision of 11/12/2026: three missiles a shot, every one of them hitting (a copy of the Tomahawk with its
# 4 s of fuel fell short at this range, one without its locomotor fell into the strait, and a volley's first blast shot
# down its other missiles): each missile of the run came down within 20 of the point it was fired at (the shipyard).
# His decision of 14/12/2026 ("6 missiles is too many, 3"): a volley of the whole ship is 3 missiles, not 3 per turret,
# with the same damage, so the shipyard falls after as many volleys as before and half as many missiles (36 before).
expect ShipyardBattleship "every missile hit: 15 or more, each came down within 20 of its aim point (-testMapProjectiles)" \
    'len(projectile_ends) >= 15 and all(float(end["distance_to_target"]) <= 20 for end in projectile_ends)'

# The owner's decision of 07/12/2026: the battleship's gun reached the whole map (the campaign gun's 20000); it reaches 1.5
# times the stock Tomahawk's range now. Two battleships held in place force-attack the shore's ground, one 10 inside its
# reach, one 10 beyond it: the first fires, the second never does (it cannot sail closer).
play ShipyardBattleshipRange FactionAmerica 660 "" "AmericaVehicleTomahawk" \
    "-testMapAttackGround ShipIn,288,250,60;ShipOut,268,950,60 -testMapShots EndShipBattleship"
expect ShipyardBattleshipRange "the battleship's gun reaches 1.5 times the stock Tomahawk's range (both read from the game)" \
    'len(ranges("EndShipBattleship")) == 2 and all(abs(r - 1.5 * ranges("AmericaVehicleTomahawk")[0]) < 0.05 for r in ranges("EndShipBattleship"))'
expect ShipyardBattleshipRange "the two targets lie just inside (5 to 15) and just beyond (5 to 15) the gun's reach" \
    '-15 <= reach_gap("ShipIn") <= -5 and 5 <= reach_gap("ShipOut") <= 15'
expect ShipyardBattleshipRange "just inside: the attack is possible from where it is; just beyond: only after moving (what the cursor shows)" \
    'ground_attack("ShipIn") == "possible" and ground_attack("ShipOut") == "possible_after_moving"'
expect ShipyardBattleshipRange "just inside it fires (2 shots or more in 20 s), just beyond it never fires" \
    'len(shot_frames("ShipIn")) >= 2 and len(shot_frames("ShipOut")) == 0'
expect ShipyardBattleshipRange "both ships stayed where they were put (held)" \
    'abs(named("ShipIn")["x"] - 900) < 1 and abs(named("ShipIn")["y"] - 250) < 1 and abs(named("ShipOut")["x"] - 900) < 1 and abs(named("ShipOut")["y"] - 950) < 1'

play ShipyardSink FactionAmerica 240
expect ShipyardSink "a killed gunboat and battleship sink: 6 s later still there, under the water's surface (z < 22)" \
    'named("Doomed")["z"] < 22 and named("Doomed2")["z"] < 22 and named("Doomed")["over_water"] == "yes"'
play ShipyardSunk FactionAmerica 600
expect ShipyardSunk "18 s after the kill both are gone" \
    'not [o for o in objects if o["name"] in ("Doomed", "Doomed2")]'

# The owner's playtest of 15/12/2026: a ship died without an explosion, only sinking slowly, and a transport killed on a
# beach sank through the ground. Each ship's death now picks its die modules by where it dies (Surfaces, END's field of
# the die modules, GameLogic/Module/DieModule.h): on the water a blast, a splash and the sinking; on land the blast, the
# burning wreck that stays on the ground and a second blast 6 s later. The FX lists are drawn, not logic: what the logic
# shows is the wreck pieces the blasts fling (OCL_QuadCannon_NormalExplosion, GenericDebris objects) and the heights.
play ShipyardDeath FactionAmerica 330 "" "GenericDebris" "-testMapTrackObjects 6"
expect ShipyardDeath "every killed ship flings wreck pieces at once (the blast's OCL, 4 or more within 1 s)" \
    'all(len(pieces(x, y, 60, 90)) >= 4 for x, y in ((1000, 800), (1000, 400), (1000, 1000), (400, 600)))'
expect ShipyardDeath "the gunboat, the tank boat and the transport killed on the water sink: 4 s later under the surface" \
    'all(track(t, x, y, 186) and track(t, x, y, 186)[0]["z"] < track(t, x, y, 186)[0]["water_z"] - 4 and track(t, x, y, 186)[0]["over_water"] == "yes" for t, x, y in (("EndShipGunboat", 1000, 800), ("EndShipTransport", 1000, 400), ("EndShipTank", 1000, 1000)))'
expect ShipyardDeath "the transport killed on land never goes into the ground (z never under the ground's height until it is gone; before: 26 under)" \
    'len(track("EndShipTransport", 400, 600)) >= 30 and all(l["over_water"] == "no" and l["z"] >= l["ground_z"] - 0.5 for l in track("EndShipTransport", 400, 600))'
expect ShipyardDeath "the wreck on land stays 5 s after its death (frame 210), and is gone after the second blast (6 s, frame 240)" \
    'track("EndShipTransport", 400, 600, 210) and not [l for l in track("EndShipTransport", 400, 600) if l["frame"] > 246]'
expect ShipyardDeath "the second blast flings wreck pieces again (new ones, frames 234 to 270)" \
    'len(pieces(400, 600, 234, 270) - pieces(400, 600, 60, 228)) >= 4'

# The owner's playtest of 15/12/2026: the ships never ranked up ("the battleship killed a lot of units and doesn't have any
# ranking"). The copied boats had no experience at all: not trainable, and worth nothing to their killer. Each ship has its
# land unit's experience now (map.ini); the battleship's kills are made by its missiles. The gunboat fires on its own;
# the battleship and the tank boat are ordered at each target as a click does (-testMapAttack): neither acquires targets
# when idle (the battleship like the Tomahawk; the tank boat keeps the tugboat's AI module, which has no
# AutoAcquireEnemiesWhenIdle).
play ShipyardVeterancy FactionAmerica 2700 "" "" "-testMapAttack VetBattleship,BattleshipTarget1,60;VetBattleship,BattleshipTarget2,360;VetBattleship,BattleshipTarget3,660;VetBattleship,BattleshipTarget4,960;VetTank,TankTarget1,60;VetTank,TankTarget2,600;VetTank,TankTarget3,1140;VetTank,TankTarget4,1680;VetTank,TankTarget3,2220"
expect ShipyardVeterancy "every transport of player1 sunk by the three ships" \
    'not of("EndShipTransport", "player1")'
expect ShipyardVeterancy "the gunboat, the battleship and the tank boat can gain experience (IsTrainable)" \
    'all(named(n)["trainable"] == "yes" for n in ("VetGunboat", "VetBattleship", "VetTank"))'
expect ShipyardVeterancy "each of them is a veteran or more after its kills (before: regular, 0 experience)" \
    'all(int(named(n)["veterancy"]) >= 1 for n in ("VetGunboat", "VetBattleship", "VetTank"))'

# The owner's playtest of 30/12/2026: a heroic gunboat did not heal ("ганбоут 3-го ранга, и у нее как будто бы нету
# авторегена"). Every trainable unit of the game repairs itself at elite and heroic rank, a module of the default object
# (Default/Object.ini, ModuleTag_DefaultAutoHealBehavior), but the game drops it from an object that is not trainable
# when its modules are read, and the civilian boats the ships are copied from are not: no ship had it. Each ship and its
# land unit at veteran, elite and heroic rank (map objects, runs.json), 150 damage at 1 s; healed = health now -
# (max health - 150). Ranks: GameData's health bonus (120%, 130%, 150%) scales both alike.
HEAL_PAIRS='(("Gunboat", "Gattling", 300), ("TankBoat", "Crusader", 480), ("Battleship", "Tomahawk", None))'
play ShipyardHeroicHeal FactionAmerica 480 "" "ChinaTankGattling;AmericaTankCrusader;AmericaVehicleTomahawk"
expect ShipyardHeroicHeal "all 18 there, each ship at its rank as its land unit (veterancy 1, 2, 3)" \
    'all(int(named(r + n)["veterancy"]) == level for r, level in (("Veteran", 1), ("Elite", 2), ("Heroic", 3)) for pair in '"${HEAL_PAIRS}"' for n in pair[:2])'
expect ShipyardHeroicHeal "each rank's health bonus as the land unit's: max health = base x 120%, 130%, 150%" \
    'all(abs(float(named(r + n)["max_health"]) - base * bonus) < 0.5 for r, bonus in (("Veteran", 1.2), ("Elite", 1.3), ("Heroic", 1.5)) for n, _, base in '"${HEAL_PAIRS}"' if base) and all(abs(float(named(r + "Battleship")["max_health"]) / float(named(r + "Tomahawk")["max_health"]) - 900 / 180) < 0.01 for r in ("Veteran", "Elite", "Heroic"))'
expect ShipyardHeroicHeal "a veteran ship heals no more than its land unit: neither does (healed 0)" \
    'all(healed("Veteran" + ship) == 0 and healed("Veteran" + land) == 0 for ship, land, _ in '"${HEAL_PAIRS}"')'
expect ShipyardHeroicHeal "an elite and a heroic ship heal as their land unit: 50 or more in 10 s, the same amount (before: 0)" \
    'all(healed(r + land) >= 50 and healed(r + ship) == healed(r + land) for r in ("Elite", "Heroic") for ship, land, _ in '"${HEAL_PAIRS}"')'

# The owner's playtest of 15/12/2026: "Unit lost" each time the supply drop's planes were shot down after the drop (EA's
# game does the same). The aircraft a special power sends, which the player never commands, are not announced now.
SENT_BY_POWERS="AmericaJetCargoPlane;AmericaJetA10Thunderbolt;ChinaJetCarpetBomber"
COMMANDED="AmericaVehicleHumvee;AmericaInfantryRanger;GLAInfantryAngryMobPistol01"
play LostUnitAnnounced FactionAmerica 15 "" "${SENT_BY_POWERS};${COMMANDED}"
expect LostUnitAnnounced "the supply drop's cargo plane, the A-10 strike and the carpet bomber: no \"Unit lost\" when shot down" \
    'all(announced.get(t) == "no" for t in ("AmericaJetCargoPlane", "AmericaJetA10Thunderbolt", "ChinaJetCarpetBomber"))'
expect LostUnitAnnounced "a Humvee, a Ranger, an angry mob member and a gunboat: \"Unit lost\" as before" \
    'all(announced.get(t) == "yes" for t in ("AmericaVehicleHumvee", "AmericaInfantryRanger", "GLAInfantryAngryMobPistol01", "EndShipGunboat"))'

# The owner's playtest of 15/12/2026: the music stopped for good at 25:18, after pauses of 20-40 s between the tracks.
# EA's skirmish scripts (SkirmishScripts.scb) as the map loaded them (GameLogic/SkirmishMusicScripts.h): each faction's
# first track starts again on the counter value its last track's silence script sets, and the next track starts 3 s
# after one has ended.
play SkirmishMusic FactionAmerica 15 "" "" "-testMapMusicScripts"
expect SkirmishMusic "after the last track of each faction the music starts again from the first (the restart clause waits for the counter value the last track sets)" \
    'len([t for t in music_on_timer if "Restart Cycle" in t["timer"]]) == 3 and all(any(a["counter"] == t["counter"] and a["value"] == t["value"] and t["timer"].strip("\x27") + "=" in a["timers"] for a in music_after_track) for t in music_on_timer if "Restart Cycle" in t["timer"])'
expect SkirmishMusic "after each of the factions' tracks the next one starts in 3 s, not 20-40 s" \
    'len([a for a in music_after_track if a["track"].startswith("\x27Game_")]) >= 30 and all(a["timers"] != "\x27\x27" and all(float(timer.rsplit("=", 1)[1]) <= 3.0 for timer in a["timers"].strip("\x27").split(";") if timer) for a in music_after_track if a["track"].startswith("\x27Game_"))'

# The owner's playtest of 15/12/2026: a move order to a group gave its move voice twice at once. A merge of 03/08/2026
# kept EA's whole evaluateContextCommand in front of the SuperHackers' split of it (#3008), so each click on the ground
# (and on a target) gave its order and its voice twice. The orders as a click gives them, to two gunboats, a gunboat
# with a tank boat, and a Crusader, a Humvee and a Ranger: one move message and one voice each.
play VoiceGroupMove FactionAmerica 600 "" "" "-testMapAudioLog -testMapSelect VoiceGunboat1+VoiceGunboat2,30;VoiceGunboat1+VoiceTankBoat,200;VoiceCrusader+VoiceHumvee+VoiceRanger,400 -testMapMove 900,330,60;900,400,230;250,500,430"
expect VoiceGroupMove "each of the three move orders: one move message, one move voice" \
    'len(moves) == 3 and all(m["messages"] == "1" for m in moves) and all(len([v for v in voices if v["frame"] == m["frame"] and "VoiceMove" in v["event"]]) == 1 for m in moves)'

python3 -I "${HERE}/ai_additions.py" "${PROFILE}/ai-spec.json" || exit 100
INFANTRY="$(python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import ai_additions; print(";".join(sorted(set(ai_additions.SIDES.values()))))' "${HERE}")"
# The transport is tracked: since it goes home after each landing (15/12/2026), where it is at the last frame depends on
# the timing of its trips. With the ships' shore clearance of 15/12/2026 it landed in player0's base at about frame 9300
# and again at 12450, and was home again at the end.
play ShipyardAI FactionAmerica 13500 "${PROFILE}/ai-spec.json" "${INFANTRY}" "-testMapTrackObjects 150"
expect ShipyardAI "player1 captured a shipyard on its shore (east) and built gunboats" \
    'any(o["player_name"] == "player1" and o["x"] > 1400 for o in of("EndTechShipyard")) and len(of("EndShipGunboat", "player1")) >= 1'
expect ShipyardAI "player1's transport crossed the strait: on the west shore's land, in player0's base (x < 560)" \
    'any(t["template"] == "EndShipTransport" and t["player_name"].strip("\x27") == "player1" and t["x"] < 560 and t["over_water"] == "no" for t in tracks)'
expect ShipyardAI "the invasion's infantry (4) unloaded in player0's base" \
    'len([o for o in objects if o["player_name"] == "player1" and o["x"] < 560 and o["contained"] == "no" and o["template"] in sys.argv[3].split(";")]) >= 4'
expect ShipyardAI "the west shipyards are not player1's (it only captures near its base)" \
    'all(named(n)["player_name"] != "player1" for n in ("ShipyardW1", "ShipyardW2"))'

if [[ -n "${KEEP_MAPS:-}" ]]; then
    mkdir -p "${KEEP_MAPS}"
    cp -R "${USER_MAPS}"/. "${KEEP_MAPS}/"
    echo "  maps kept in ${KEEP_MAPS}"
fi
echo "  logic CRCs:"; sed 's/^/    /' "${LOG_DIR}/crc.txt"
echo "-- ${fail} failed"
exit "${fail}"
