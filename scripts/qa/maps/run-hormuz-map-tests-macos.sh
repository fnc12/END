#!/usr/bin/env bash
# Headless test (macOS) of the skirmish map "Straight to Hormuz" (scripts/qa/maps/hormuz/build_hormuz_map.py,
# docs/WORKDIR/planning/END-TERRAIN-EDITOR-DESIGN.md, the Hormuz row).
#
# Usage:
#   ./scripts/qa/maps/run-hormuz-map-tests-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# 1. build_hormuz_map.py makes the map with the END Editor's agent commands only, into a throwaway profile's user Maps
#    folder (as <Maps>/Straight to Hormuz/Straight to Hormuz.endmap, the file the skirmish list shows).
#    check_base_areas.py reads it back through the editor: every start's base area (InnerPerimeter<n>) still buildable
#    after the map's dressing (09/12/2026): nothing in it that blocks a building, its ground flat enough.
#    check_beaches.py: every beach (next to each shipyard, two on Kharg) slopes into the coast with no sheer sides and its
#    light sand is no rectangle (the owner's playtest of 15/12/2026: light rectangles, the coast in steps).
# 2. The game plays it headless (seed 1, -noaudio), three runs:
#    - HormuzLoad (900 frames, three computer players): the map starts as a 4-player skirmish, the END trigger set
#      compiles and runs (7 triggers, no missing function, no trigger failure), the oil income is shown at $100, the
#      four shipyards and seven derricks are the neutral player's, and the pathfinder's cells: the strait is water, the
#      shores and Kharg are land, the beaches are passable ground. Then every cell of the band between the two shores
#      (the strait and its coasts, the whole width of the map): no ground cell of the north shore joins one of the south
#      shore (a flood fill over the cells a ground locomotor may enter): nobody reaches the other shore on foot.
#    - HormuzAI (one computer player across the strait from the local player, who does nothing): the computer captures
#      a shipyard on its shore, builds ships, and its invasion lands on the local player's shore (its transport and
#      infantry there came by sea, there is no land path). After it unloads, the transport sails home to a shipyard and
#      brings the next wave (../shipyard/check_ferry.py on -testMapTrackObjects lines; the owner's playtest of
#      15/12/2026: it stayed in the enemy's base).
#    - HormuzNoShipyard (a test copy whose script destroys the shipyards at 8 minutes): the computer builds its
#      superweapon.
#    - HormuzFour (three computer players): a whole game's start with every slot taken, for the logic CRC.
#    - HormuzLoad also checks the two hill towns (07/12/2026, the owner's design): their buildings stand on the plateau,
#      their squares are flat high ground, and each square is reached on foot from its shore (a flood fill of the cells).
#    - HormuzTown (a test copy whose script puts two battleships on the strait and a Tunnel Network in the north town's
#      square and one on the shore): the battleship shells the shore tunnel, but neither an attack on the town's tunnel
#      nor a force attack on the square's ground is possible, and it fires no shot at the town.
#    - HormuzShell (the same copy, 10 s): the battleship fires a volley of three missiles (the Tomahawk's, at the game's
#      size), two from the forward turret and one from the after turret, each from a muzzle of its turret above the deck,
#      and every missile comes down where it was fired; the shore's tunnel takes the volley's damage split over them.
#    - HormuzTension (a test copy, hormuz/tension-test.json; the owner's playtest of 08/12/2026: ships fought off his shore
#      all game, the oil price stayed at 100): four ships killed on the strait off the south-west shore, the shipyard
#      there (the local player's) and a Patriot next to it on the shore: the tension rises by 4 x 10 + 2 x 50 = 140; a
#      Humvee killed in the main base adds nothing (the area "Strait Shore": the water and 180 units of each shore).
#    - HormuzFirstShot, HormuzFirstShotBase, HormuzFirstShotLevel (test copies, hormuz/first-shot*-test.json; the owner's
#      design of 08/12/2026): a computer's Ranger hits the local player's Dozer on the shore: at once TensionLevel 1,
#      TensionPoints 100 and the price $120 (before the first "Oil price" tick); the same hit in the main base changes
#      nothing; a hit after three Patriots died on the shore (150, level 1) leaves 150.
#    - The countdowns at the top right (the owner's playtest of 08/12/2026, Russian data: "MISSING:
#      'GUI:SpecialAbilityRangerCaptureBuilding': 0:15" after HormuzFirstShot's script gave a Ranger to the computer at
#      frame 0): every countdown a player can get (a power with PublicTimer = Yes of an object a button builds, the game's
#      INI and the map's) has its label in every language of the game data and in STRINGS_BIGS
#      (check_countdown_labels.py); in every run, each countdown shown (TEST_MAP superweapon_timer) is of a power with a
#      public timer and its label is found; HormuzNoShipyard's computer superweapon shows one.
#    - HormuzSupW (the owner's playtest of 07/12/2026: a USA Superweapon General computer, Medium, took no shipyard): the
#      computer at the south-west start builds a Barracks and captures a shipyard on its shore.
#    - HormuzHunt, HormuzStranded (the owner's let's play of 11/12/2026) and HormuzFreshHunt, HormuzFreshCapture,
#      HormuzCaptureTeam (his online game of 13/12/2026): the computer's infantry does not walk to its shore and stand
#      there: no hunt of what it cannot reach (also a structure built a moment ago across the water), no stranded
#      invasion, a shipyard capture team that captures shipyards only.
#    The logic CRC of each run is written to logs/hormuz-map/crc.txt (the other platforms' runs are compared with it).
# Logs: logs/hormuz-map/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# STRINGS_BIGS (more .big files with a generals.csf, space separated: other languages, e.g. 00RussianZH.big),
# PLAY_TIMEOUT seconds per run (default 900), KEEP_MAPS=<folder> to keep the made map there (for the other platforms),
# AI_FRAMES (default 12000: the computer's invasion destroys the idle local player's Command Center at about 12200), AI_SEED (default 1).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-900}"
HERE="${PROJECT_ROOT}/scripts/qa/maps/hormuz"
LOG_DIR="${PROJECT_ROOT}/logs/hormuz-map"
AI_FRAMES="${AI_FRAMES:-12000}"
AI_SEED="${AI_SEED:-1}"
NAME="Straight to Hormuz"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
MAP="${USER_MAPS}/${NAME}/${NAME}.endmap"
mkdir -p "${USER_MAPS}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}/crc.txt"

fail=0
pass() { echo "PASS  $1"; }
failed() { echo "FAIL  $1"; fail=$((fail + 1)); }
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then pass "$1"; else failed "$1"; fi
}

# The map and every test copy of the runs below in one editor session (build_hormuz_map.py --copy: the copies are the
# files a session of their own makes, one map build instead of thirteen), each copy into a Maps folder of its own.
TEST_MAPS="${PROFILE}/test-maps"
COPIES=(--copy "${TEST_MAPS}" "${HERE}/no-shipyard-test.json"
        --copy "${PROFILE}/town-maps" "${HERE}/town-test.json"
        --copy "${PROFILE}/tension-maps" "${HERE}/tension-test.json")
for copy in HormuzFirstShot:first-shot HormuzFirstShotBase:first-shot-base HormuzFirstShotLevel:first-shot-level \
            HormuzBattleshipArmor:battleship-armor HormuzHunt:hunt HormuzStranded:stranded HormuzFreshHunt:fresh-hunt \
            HormuzFreshCapture:fresh-capture HormuzCaptureTeam:capture-team; do
    COPIES+=(--copy "${PROFILE}/${copy%%:*}-maps" "${HERE}/${copy#*:}-test.json")
done
"${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-1800}" python3 -I "${HERE}/build_hormuz_map.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${USER_MAPS}" "${COPIES[@]}" \
    > "${LOG_DIR}/build.log" 2>&1
check "the map made with the editor's agent commands" "$([[ -f "${MAP}" ]]; echo $?)"
[[ -f "${MAP}" ]] || { tail -20 "${LOG_DIR}/build.log"; exit "${fail}"; }
# The dressing (09/12/2026, the owner: the map looked empty) leaves every start's base area buildable: no object in it
# that stops a building (only shrubs and what a building clears), the ground under a building's footprint within the
# game's height rule everywhere near the start and on at least 85 % of the area (check_base_areas.py, through the editor).
"${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-900}" python3 -I "${HERE}/check_base_areas.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${MAP}" > "${LOG_DIR}/base-areas.log" 2>&1
check "every start's base area is buildable: nothing in it blocks a building, the ground flat enough (check_base_areas.py)" \
    "$(grep -q '^-- 0 failed$' "${LOG_DIR}/base-areas.log"; echo $?)"
grep -E "^(objects|FAIL)" "${LOG_DIR}/base-areas.log" | sed 's/^/  /'
# The owner's playtest of 15/12/2026: a light rectangle with hard edges next to every shipyard, the coast in steps (each
# beach was a straight ramp with sheer sides and a painted rectangle). Every beach: no sheer side along the ramp's edges,
# its sand no rectangle (check_beaches.py, through the editor).
"${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-900}" python3 -I "${HERE}/check_beaches.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${MAP}" > "${LOG_DIR}/beaches.log" 2>&1
check "every beach slopes into the coast (no sheer sides) and its sand is no rectangle (check_beaches.py)" \
    "$(grep -q '^-- 0 failed$' "${LOG_DIR}/beaches.log"; echo $?)"
grep -E "^(PASS|FAIL)" "${LOG_DIR}/beaches.log" | sed 's/^/  /'
# The owner's playtest of 06/12/2026: a tooltip showed "\n" (the builder copied map.str's escapes into the map). The map's
# strings hold real line breaks, never a backslash followed by n.
check "the map's strings have no literal \\n (the shipyard's tooltips)" "$(python3 -I -c '
import sqlite3, sys
rows = sqlite3.connect("file:" + sys.argv[1] + "?mode=ro", uri=True).execute("select label, text from map_strings").fetchall()
bad = [label for label, text in rows if "\\n" in text]
print("labels with a literal \\n:", bad, file=sys.stderr)
sys.exit(1 if bad or not rows else 0)' "${MAP}" 2>> "${LOG_DIR}/build.log"; echo $?)"

# Every label of the map's INI (DisplayName, a button's TextLabel and DescriptLabel, ...) that names a map string (MAP:...)
# is one of the map's strings.
check "every MAP: label of the map's INI is one of the map's strings" "$(python3 -I -c '
import re, sqlite3, sys
database = sqlite3.connect("file:" + sys.argv[1] + "?mode=ro", uri=True)
strings = {label.lower() for (label,) in database.execute("select label from map_strings")}
labels = set()
for (text,) in database.execute("select text from map_ini"):
    for line in bytes(text).decode("latin-1").splitlines():
        line = line.split(";")[0]
        labels.update(re.findall(r"=\s*(MAP:\S+)", line, re.IGNORECASE))
missing = sorted(label for label in labels if label.lower() not in strings)
print("labels:", len(labels), "not in map_strings:", missing, file=sys.stderr)
sys.exit(1 if missing or not labels else 0)' "${MAP}" 2>> "${LOG_DIR}/build.log"; echo $?)"

# Every countdown a player of the map can get has its label in every language (the game's strings or the map's).
check "every countdown a player can get (PublicTimer = Yes) has its label GUI:<power> in every language" \
    "$(python3 -I "${PROJECT_ROOT}/scripts/qa/maps/check_countdown_labels.py" "${ZH_DATA}" "${MAP}" ${STRINGS_BIGS:-} \
        > "${LOG_DIR}/countdown-labels.log" 2>&1; echo $?)"
tail -1 "${LOG_DIR}/countdown-labels.log" | sed 's/^/  /'

# The points of the cell checks, and every cell centre of the band between the shores (geometry of the builder).
python3 -I - "${HERE}" "${PROFILE}" <<'EOF'
import sys
sys.path.insert(0, sys.argv[1])
import build_hormuz_map as hormuz
north, south = hormuz.NORTH_COAST, hormuz.SOUTH_COAST
named = {
    "water_west": (800, 1650), "water_east": (2700, 1650), "water_north_of_kharg": (1750, 2350),
    "water_south_of_kharg": (1750, 1600), "north_land": (800, 2600), "south_land": (800, 800),
    "kharg": hormuz.KHARG,
}
for name, x, shore in hormuz.SHIPYARDS:
    low, high = hormuz.beach(hormuz.BEACH_X[name], shore)
    # On the beach 60 units up from the coast line, above the water: dry passable ground.
    named["beach_" + name] = (low[0], (low[1] + high[1]) / 2 + (60 if high[1] > low[1] else -60))
for town in hormuz.TOWNS:
    half, low, high = hormuz.TOWN_SQUARE
    side = "north" if town[2] > 0 else "south"
    named["square_" + side] = hormuz.town_point(town, 0, (low + high) / 2)
    named["shore_" + side] = (1300, 2600) if town[2] > 0 else (1300, 900)
with open(sys.argv[2] + "/named-cells.txt", "w") as out:
    for name, (x, y) in named.items():
        out.write("%s %.1f %.1f\n" % (name, x, y))
lowest = min(y for _, y in south) - 100
highest = max(y for _, y in north) + 100
band = []
for row in range(int(lowest) // 10, int(highest) // 10 + 1):
    for column in range(hormuz.SIZE // 10):
        band.append("%d,%d" % (column * 10 + 5, row * 10 + 5))
with open(sys.argv[2] + "/band-cells.txt", "w") as out:
    out.write(";".join(band))
# The cells around each town, from its shore up to the map's edge (the flood fill to the square).
town_cells = []
for x0, y0, x1, y1 in ((1300, 2450, 2200, 3490), (1300, 10, 2200, 1250)):
    for row in range(y0 // 10, y1 // 10):
        for column in range(x0 // 10, x1 // 10):
            town_cells.append("%d,%d" % (column * 10 + 5, row * 10 + 5))
with open(sys.argv[2] + "/town-cells.txt", "w") as out:
    out.write(";".join(town_cells))
with open(sys.argv[2] + "/named-points.txt", "w") as out:
    out.write(";".join("%.1f,%.1f" % point for point in named.values()))
EOF

play() {  # name, frames, ai count, seed, extra arguments...
    local name="$1" frames="$2" ai="$3" seed="$4"
    shift 4
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${PLAY_MAP:-${MAP}}" \
          -testMapFrames "${frames}" -testMapSeed "${seed}" -testMapFaction FactionAmerica -testMapStart 1 \
          -testMapAI "${ai}" "$@" ) > "${LOG_DIR}/${name}.log" 2>&1
    echo "exit $?" >> "${LOG_DIR}/${name}.log"
    grep -a -E "^TEST_MAP (ok|error|start|end_triggers |logic_crc|trigger )" "${LOG_DIR}/${name}.log" | sed "s/^/  ${name}: /"
    echo "${name} $(grep -a -o -E '^TEST_MAP logic_crc frame=[0-9]+ crc=[0-9A-F]+' "${LOG_DIR}/${name}.log" | sed 's/^TEST_MAP logic_crc //')" >> "${LOG_DIR}/crc.txt"
    check "${name}: the map ran ${frames} frames as a skirmish" \
        "$(grep -a -q -E "^TEST_MAP ok frames=${frames} mode=skirmish" "${LOG_DIR}/${name}.log"; echo $?)"
}

# Checks on the TEST_MAP lines of a run with a Python expression over `objects` (list_object lines as dicts, numbers as
# floats), `cells` ({name: cell line as a dict}) and `lines` (all TEST_MAP lines).
expect() {  # run, description, expression
    local result
    result="$(python3 -I -c '
import re, sys
objects, cells, lines, tracks = [], {}, [], []
named = {}
for line in open(sys.argv[3]):
    name, x, y = line.split()
    named["%.1f,%.1f" % (float(x), float(y))] = name
for line in open(sys.argv[1], encoding="latin-1"):
    if not line.startswith("TEST_MAP "):
        continue
    lines.append(line.rstrip("\n"))
    if line.startswith("TEST_MAP list_object "):
        fields = dict(re.findall(r"(\w+)=(\x27[^\x27]*\x27|\S+)", line[len("TEST_MAP list_object "):]))
        fields = {k: v.strip("\x27") for k, v in fields.items()}
        for key in ("x", "y", "z"):
            fields[key] = float(fields[key])
        objects.append(fields)
    elif line.startswith("TEST_MAP track_object "):
        fields = dict(re.findall(r"(\w+)=(\x27[^\x27]*\x27|\S+)", line[len("TEST_MAP track_object "):]))
        fields = {k: v.strip("\x27") for k, v in fields.items()}
        for key in ("x", "y"):
            fields[key] = float(fields[key])
        tracks.append(fields)
    elif line.startswith("TEST_MAP cell "):
        fields = dict(re.findall(r"(\w+)=(\x27[^\x27]*\x27|\S+)", line[len("TEST_MAP cell "):]))
        key = "%.1f,%.1f" % (float(fields["x"]), float(fields["y"]))
        if key in named:
            cells[named[key]] = fields
def of(template, player=None):
    return [o for o in objects if o["template"] == template and (player is None or o["player_name"] == player)]
def named_id(name):
    return [o for o in objects if o["name"] == name][0]["id"]
# The shore of the computer player1: that of the shipyards it holds (north: y above the middle of the map).
held = [o["y"] > 1750 for o in of("EndTechShipyard", "player1")]
ai_north = bool(held) and all(held)
def other_shore(o):
    return o["y"] < 1150 if ai_north else o["y"] > 2080
infantry = sys.argv[4].split(";")
print("yes" if eval(sys.argv[2]) else "no")
 ' "${LOG_DIR}/$1.log" "$3" "${PROFILE}/named-cells.txt" "${INFANTRY:-}" 2>&1)"
    check "$1: $2" "$([[ "${result}" == yes ]]; echo $?)"
}

# The PASS / FAIL lines of shipyard/check_ferry.py for a run (the computer player1's transport after it landed).
ferry() {  # run, extra arguments...
    local output run="$1"
    shift
    output="$(python3 -I "${PROJECT_ROOT}/scripts/qa/maps/shipyard/check_ferry.py" "${LOG_DIR}/${run}.log" player1 \
        AmericaCommandCenter "$@" 2>&1)"
    echo "${output}" | sed -E "s/^(PASS|FAIL|INFO)  /\1  ${run}: /" | cut -c1-600
    fail=$((fail + $(echo "${output}" | grep -c '^FAIL')))
    echo "${output}" | grep -q -E '^(PASS|FAIL)' || failed "${run}: check_ferry.py printed no check"
}

TOWN_BUILDINGS="$(python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import build_hormuz_map as h; print(";".join(sorted({t for t, _, _ in h.TOWN_BUILDINGS})))' "${HERE}")"
play HormuzLoad 900 3 1 -testMapListObjects "EndTechShipyard;TechOilDerrick;${TOWN_BUILDINGS}" \
    -testMapCells "$(cat "${PROFILE}/named-points.txt");$(cat "${PROFILE}/band-cells.txt");$(cat "${PROFILE}/town-cells.txt")"
expect HormuzLoad "four start positions, the map's name in the list" \
    'any(" mode=skirmish positions=4 " in l for l in lines) and any("TEST_MAP map_name" in l and "Straight to Hormuz" in l for l in lines)'
expect HormuzLoad "the trigger set compiled and runs: 7 triggers, no missing function, none failed" \
    'any(l.startswith("TEST_MAP end_triggers active=yes triggers=7 ") and l.endswith("missing_functions=-") for l in lines) and not [l for l in lines if l.startswith("TEST_MAP trigger ") and " failed=0 " not in l]'
expect HormuzLoad "the oil income shown, \$100 a barrel at the start" \
    'any(l.startswith("TEST_MAP oil_income_display type=\x27TechOilDerrick\x27") and l.endswith("income=100") for l in lines)'
# The owner's playtest of 08/12/2026: the hover tooltip of the shipyard and of the ships showed "MISSING": the map's INI
# (DisplayName) was read before the map's strings. Every text the player reads about the listed objects and the units
# their build buttons make (TEST_MAP list_text: the name the hover tooltip shows, each button's text and tooltip) is
# found in the game's or the map's strings: the shipyard and the four ships, every object the map's INI defines.
expect HormuzLoad "the shipyard's and each ship's name (hover tooltip), buttons and tooltips found in the strings, not MISSING" \
    'all(any(l.startswith("TEST_MAP list_text ") and " template=" + t + " field=display_name " in l for l in lines) for t in ("EndTechShipyard", "EndShipTransport", "EndShipGunboat", "EndShipTank", "EndShipBattleship")) and not [l for l in lines if l.startswith("TEST_MAP list_text ") and not l.endswith(" found=yes")]'
expect HormuzLoad "four shipyards and seven derricks (three on Kharg), all the neutral player's" \
    'len(of("EndTechShipyard")) == 4 and len(of("TechOilDerrick")) == 7 and all(o["player"] == "0" for o in objects)'
# The owner's design of 07/12/2026: a town on the hills of each shore's far edge, out of the battleship's reach (10 or more
# above a ship, which floats at 26: its gun cannot aim there).
expect HormuzLoad "a town of 11 buildings on each shore's hills, every building on the plateau (z 46 or more)" \
    'len([o for o in objects if o["template"].startswith("Mogadishu") and o["y"] > 2900]) == 11 and len([o for o in objects if o["template"].startswith("Mogadishu") and o["y"] < 600]) == 11 and all(o["z"] >= 46 for o in objects if o["template"].startswith("Mogadishu"))'
expect HormuzLoad "each town's square is flat dry high ground (46 or more) that ground units can enter" \
    'all(float(cells[n]["ground_z"]) >= 46 and cells[n]["ground_locomotor"] == "yes" and cells[n]["underwater"] == "no" for n in ("square_north", "square_south"))'
expect HormuzLoad "the strait is water (also on both sides of Kharg), ground units cannot enter it" \
    'all(cells[n]["type"] == "water" and cells[n]["ground_locomotor"] == "no" and cells[n]["water_locomotor"] == "yes" for n in ("water_west", "water_east", "water_north_of_kharg", "water_south_of_kharg"))'
expect HormuzLoad "the shores and Kharg are dry passable land" \
    'all(cells[n]["underwater"] == "no" and cells[n]["ground_locomotor"] == "yes" for n in ("north_land", "south_land", "kharg"))'
expect HormuzLoad "every beach is dry passable ground just above the water" \
    'all(cells[n]["underwater"] == "no" and cells[n]["type"] == "clear" and cells[n]["ground_locomotor"] == "yes" for n in cells if n.startswith("beach_"))'
# No land path: a flood fill from the north edge of the band over the cells a ground locomotor may enter.
result="$(python3 -I - "${LOG_DIR}/HormuzLoad.log" <<'EOF'
import re, sys
ground = {}
for line in open(sys.argv[1], encoding="latin-1"):
    if line.startswith("TEST_MAP cell ") and " cell=" in line:
        cell = tuple(int(v) for v in re.search(r" cell=(-?\d+),(-?\d+) ", line).groups())
        ground[cell] = " ground_locomotor=yes " in line
rows = sorted({y for _, y in ground})
columns = sorted({x for x, _ in ground})
if len(ground) < 40000:
    print("too few cells: %d" % len(ground)); sys.exit()
top, bottom = rows[-1], rows[0]
todo = [cell for cell in ground if cell[1] == top and ground[cell]]
seen = set(todo)
while todo:
    x, y = todo.pop()
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            neighbour = (x + dx, y + dy)
            if neighbour not in seen and ground.get(neighbour):
                seen.add(neighbour)
                todo.append(neighbour)
print("crossed" if any(y == bottom for _, y in seen) else "separate %d cells %d reached" % (len(ground), len(seen)))
EOF
)"
echo "  band: ${result}"
check "HormuzLoad: no land path between the shores (flood fill of ground cells over the strait)" \
    "$([[ "${result}" == separate* ]]; echo $?)"

# Each town's square is reached on foot from its shore: a flood fill over the ground cells around the town.
result="$(python3 -I - "${LOG_DIR}/HormuzLoad.log" "${PROFILE}/named-cells.txt" <<'PYTHON'
import re, sys
ground = {}
for line in open(sys.argv[1], encoding="latin-1"):
    if line.startswith("TEST_MAP cell ") and " cell=" in line:
        x, y = (float(v) for v in re.search(r" x=(\S+) y=(\S+) ", line).groups())
        ground[(int(x) // 10, int(y) // 10)] = " ground_locomotor=yes " in line
named = {}
for line in open(sys.argv[2]):
    name, x, y = line.split()
    named[name] = (int(float(x)) // 10, int(float(y)) // 10)
answers = []
for town in ("north", "south"):
    start, goal = named["shore_" + town], named["square_" + town]
    todo, seen = [start], {start}
    while todo:
        x, y = todo.pop()
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                cell = (x + dx, y + dy)
                if cell not in seen and ground.get(cell):
                    seen.add(cell)
                    todo.append(cell)
    answers.append("%s:%s" % (town, "reached" if goal in seen and ground.get(start) else "not_reached"))
print(" ".join(answers))
PYTHON
)"
echo "  towns: ${result}"
check "HormuzLoad: each town's square is reached on foot from its shore (a flood fill of ground cells)" \
    "$([[ "${result}" == "north:reached south:reached" ]]; echo $?)"

INFANTRY="$(python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import ai_additions; print(";".join(sorted(set(ai_additions.SIDES.values()))))' "${PROJECT_ROOT}/scripts/qa/maps/shipyard")"
play HormuzAI "${AI_FRAMES}" 1 "${AI_SEED}" -testMapTrackObjects 150 \
    -testMapListObjects "EndTechShipyard;EndShipTransport;EndShipGunboat;EndShipTank;EndShipBattleship;AmericaCommandCenter;${INFANTRY}"
# The second start with this profile finds the map in the user MapCache.ini: the skirmish list's entry (printed before
# the test reads the map again) has the map's own name. It was "MISSING: 'MAP:StraitOfHormuz'" (07/12/2026, the owner's
# Windows PC): a cached map's label was looked up in the game's strings only, not in the END map file's.
expect HormuzAI "the skirmish list shows the cached map by its own name, not MISSING" \
    'any(l.startswith("TEST_MAP map_list_name ") and "Straight to Hormuz" in l for l in lines) and not any(l.startswith("TEST_MAP map_list_name ") and "MISSING" in l for l in lines)'
expect HormuzAI "the ships' names (their hover tooltips) found in the strings, not MISSING" \
    'any(l.startswith("TEST_MAP list_text ") and " template=EndShip" in l for l in lines) and not [l for l in lines if l.startswith("TEST_MAP list_text ") and not l.endswith(" found=yes")]'
expect HormuzAI "the computer player captured shipyards on its own shore only, and built ships" \
    'held and len(set(held)) == 1 and any(o["template"].startswith("EndShip") and o["player_name"] == "player1" for o in objects)'
expect HormuzAI "its transport crossed the strait: on the other shore's land" \
    'any(other_shore(o) and o["over_water"] == "no" for o in tracks if o["template"] == "EndShipTransport" and o["player_name"] == "player1")'
# The owner's playtest of 15/12/2026 on Bay of Pigs: the computer's transport unloaded in his base and stayed there for
# the rest of the game. Here too (fork/master at aa884f303: it landed at frame 8250 and was still at (934,1000), empty,
# in its invasion team, at frame 18000). Now it sails home after it unloads and brings the next wave (check_ferry.py;
# with the fix it lands at frames 8250 and 11700).
ferry HormuzAI --waves 2
expect HormuzAI "its infantry got out on the other shore (no land path: they came by sea)" \
    'held and len([o for o in objects if o["player_name"] == "player1" and other_shore(o) and o["contained"] == "no" and o["template"] in infantry]) >= 1'
# The computer that loses its shipyards (a test copy of the map whose script destroys the four at 8 minutes, built
# into another Maps folder): it builds its superweapon (ai_additions.py; the stock scripts fire it when ready).
SUPERWEAPONS="$(python3 -I -c 'import sys; sys.path.insert(0, sys.argv[1]); import ai_additions; print(";".join(sorted(set(ai_additions.SUPERWEAPONS.values()))))' "${PROJECT_ROOT}/scripts/qa/maps/shipyard")"
# The game finds a map only in the user Maps folder (<name>/<name>.endmap): the copy goes there under a name of its own.
mkdir -p "${USER_MAPS}/HormuzNoShipyard"
cp "${TEST_MAPS}/${NAME}/${NAME}.endmap" "${USER_MAPS}/HormuzNoShipyard/HormuzNoShipyard.endmap"
PLAY_MAP="${USER_MAPS}/HormuzNoShipyard/HormuzNoShipyard.endmap" play HormuzNoShipyard 27000 1 1 \
    -testMapListObjects "EndTechShipyard;${SUPERWEAPONS}"
# A destroyed shipyard stays as its rubble (KeepObjectDie, as a destroyed oil derrick), the neutral player's.
expect HormuzNoShipyard "the shipyards destroyed (rubble, the neutral player's), the computer player built its superweapon" \
    'all(o["player"] == "0" for o in of("EndTechShipyard")) and any(o["player_name"] == "player1" for o in objects if o["template"] != "EndTechShipyard")'
expect HormuzNoShipyard "its superweapon's countdown is shown, a power with a public timer, its label found" \
    'any(l.startswith("TEST_MAP superweapon_timer player=") and " public_timer=yes " in l and l.endswith(" found=yes") for l in lines)'
# The towns out of the battleship's reach (a test copy: two battleships of the local player on the strait, its Tunnel
# Network in the north town's square and one on the north shore; the run's Ctrl clicks force the attacks).
mkdir -p "${USER_MAPS}/HormuzTown"
cp "${PROFILE}/town-maps/${NAME}/${NAME}.endmap" "${USER_MAPS}/HormuzTown/HormuzTown.endmap"
PLAY_MAP="${USER_MAPS}/HormuzTown/HormuzTown.endmap" play HormuzTown 1500 1 1 \
    -testMapAttack "Shelling,ShoreTunnel,60,force;Shelling2,TownTunnel,60,force" -testMapAttackGround "Shelling2,1760,3385,600" \
    -testMapShots EndShipBattleship -testMapListObjects "EndShipBattleship;GLATunnelNetwork"
expect HormuzTown "the battleship shells the shore: its attack possible, it fires, the shore's tunnel destroyed" \
    'any(l.startswith("TEST_MAP attack ") and l.endswith("can_attack=possible") for l in lines) and len([l for l in lines if l.startswith("TEST_MAP shot ") and " object=" + named_id("Shelling") + " " in l]) >= 2 and not [o for o in objects if o["name"] == "ShoreTunnel"]'
expect HormuzTown "an attack on the town's tunnel and a force attack on its square are refused (what the cursor shows)" \
    'len([l for l in lines if (l.startswith("TEST_MAP attack ") or l.startswith("TEST_MAP attack_ground ")) and l.endswith("can_attack=invalid_shot")]) == 2'
expect HormuzTown "the second battleship fired no shot at the town, its tunnel unharmed" \
    'not [l for l in lines if l.startswith("TEST_MAP shot ") and " object=" + named_id("Shelling2") + " " in l] and [float(o["health"]) == float(o["max_health"]) for o in objects if o["name"] == "TownTunnel"] == [True]'
# The owner's playtest of 11/12/2026: "I can see a beautiful effect but I cannot see the missiles". A weapon the map's INI
# defines (EndBattleshipGun) never found its projectile object (the game resolved the names once, before any map), so the
# battleship fired nothing that flew: GameLogic::loadMapINI resolves them after the map's INI now. Its shot is a volley of
# three missiles, one from each barrel (the owner's decision of 11/12/2026: its fire effect flashes at three muzzles),
# the Tomahawk's at the game's size, the shot's damage split over them. The same test copy, a 10 s run with the
# projectiles traced (-testMapProjectiles): each gun fires 3 missiles 250 ms apart, each from another of its turret's
# three muzzles above the deck (launch bones; EA's battleship had none, its shot started at the waterline; the after
# turret's art points backwards, and its bones were turned about the model's origin, so its missiles started past the
# bow), and every missile comes down where it was fired: the copy of the Tomahawk had its fuel for 4 s and no motor
# (the AI module's locomotor was lost with the module), and a volley's first blast shot down its other missiles.
# The owner's decision of 14/12/2026: "6 missiles is too many, 3". The ship's volley is 3 missiles now, two from the
# forward gun (SECONDARY, slot 2) and one from the after gun (PRIMARY, slot 1), both turrets firing together, with the
# volley's damage unchanged (3 x 133.333 = 400, 6 x 66.667 before). Each gun fires once its own turret is on the target
# (TurretAI): here the tunnel lies astern, the after turret's natural angle, so its missile leaves at once and the
# forward turret's two about 1.6 s later, when it has turned round (seen: frames 69, then 118 and 126).
PLAY_MAP="${USER_MAPS}/HormuzTown/HormuzTown.endmap" play HormuzShell 300 1 1 -testMapAttack "Shelling,ShoreTunnel,60,force" \
    -testMapShots EndShipBattleship -testMapProjectiles EndBattleshipMissile -testMapListObjects "EndShipBattleship;GLATunnelNetwork"
expect HormuzShell "one volley of 3 shots: the forward gun 2, 250 ms (7 or 8 frames) apart, the after gun 1 (TEST_MAP shot)" \
    '(lambda after, forward: len(after) == 1 and len(forward) == 2 and 7 <= forward[1] - forward[0] <= 8)(*[[int(l.split("frame=")[1].split()[0]) for l in lines if l.startswith("TEST_MAP shot ") and " object=" + named_id("Shelling") + " " in l and " slot=%d " % slot in l] for slot in (1, 2)])'
expect HormuzShell "each gun has 3 barrels, each with its own muzzle above the deck (TEST_MAP launch: 3 points 2 to 8 apart, 10 or more up)" \
    '(lambda launches: len(launches) == 6 and all(len([l for l in launches if " slot=%d " % slot in l and " barrels=3 " in l]) == 3 for slot in (1, 2)) and all(float(l.rsplit("offset=", 1)[1].split(",")[2]) >= 10 for l in launches) and all(2 <= ((a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2) ** 0.5 <= 8 for slot in (1, 2) for a in [[float(v) for v in l.rsplit("offset=", 1)[1].split(",")] for l in launches if " slot=%d " % slot in l] for b in [[float(v) for v in l.rsplit("offset=", 1)[1].split(",")] for l in launches if " slot=%d " % slot in l] if a != b))([l for l in lines if l.startswith("TEST_MAP launch ") and " object=" + named_id("Shelling") + " " in l])'
expect HormuzShell "each gun's muzzles are on its own turret: on the hull (96 along, 13 across), the after gun's behind the middle, the forward gun's ahead" \
    '(lambda ship: (lambda angle, points: len(points) == 6 and all(abs(a) <= 96 and abs(c) <= 13 for slot, a, c in points) and all(a < 0 for slot, a, c in points if slot == 1) and all(a > 0 for slot, a, c in points if slot == 2))(float(ship["exact"].split(",")[3]), [(int(l.split(" slot=")[1].split()[0]), float(o[0]) * __import__("math").cos(float(ship["exact"].split(",")[3])) + float(o[1]) * __import__("math").sin(float(ship["exact"].split(",")[3])), -float(o[0]) * __import__("math").sin(float(ship["exact"].split(",")[3])) + float(o[1]) * __import__("math").cos(float(ship["exact"].split(",")[3]))) for l in lines if l.startswith("TEST_MAP launch ") and " object=" + ship["id"] + " " in l for o in [l.rsplit("offset=", 1)[1].split(",")]]))([o for o in objects if o["name"] == "Shelling"][0])'
expect HormuzShell "its missiles are EndBattleshipMissile at the game's size (Scale 1, the Tomahawk's), not the 4 x shell" \
    'all(" projectile=EndBattleshipMissile projectile_scale=1.000 " in l for l in lines if l.startswith("TEST_MAP launch ") and " template=EndShipBattleship " in l)'
expect HormuzShell "3 missiles, each started at another muzzle (within 3 of a barrel's launch point): 2 of the forward gun's, 1 of the after gun's" \
    '(lambda ship, launches, firsts: len(firsts) == 3 and (lambda nearest: len(set(nearest)) == 3 and sorted(n.split("/")[0] for n in nearest) == ["1", "2", "2"])([min(launches, key=lambda b: (b[1] - p[0]) ** 2 + (b[2] - p[1]) ** 2 + (b[3] - p[2]) ** 2)[0] for p in firsts.values()]) and all(min(((b[1] - p[0]) ** 2 + (b[2] - p[1]) ** 2 + (b[3] - p[2]) ** 2) ** 0.5 for b in launches) <= 3 for p in firsts.values()))([o for o in objects if o["name"] == "Shelling"][0], [(l.split(" slot=")[1].split()[0] + "/" + l.split(" barrel=")[1].split()[0], float(o["x"]) + float(l.rsplit("offset=", 1)[1].split(",")[0]), float(o["y"]) + float(l.rsplit("offset=", 1)[1].split(",")[1]), float(o["z"]) + float(l.rsplit("offset=", 1)[1].split(",")[2])) for o in objects if o["name"] == "Shelling" for l in lines if l.startswith("TEST_MAP launch ") and " object=" + o["id"] + " " in l], dict(reversed([(l.split(" id=")[1].split()[0], tuple(float(l.split(" %s=" % c)[1].split()[0]) for c in "xyz")) for l in lines if l.startswith("TEST_MAP projectile ") and " launcher=" + named_id("Shelling") + " " in l])))'
expect HormuzShell "every missile came down where it was fired (within 20 of its aim point), none fell short or was shot down" \
    '(lambda ends: len(ends) == 3 and all(float(l.split("distance_to_target=")[1]) <= 20 for l in ends))([l for l in lines if l.startswith("TEST_MAP projectile_end ") and " launcher=" + named_id("Shelling") + " " in l])'
expect HormuzShell "the shore's tunnel took the volley's damage: 3 x 133.333 = 400 of its 1000 (as the 6 x 66.667 before)" \
    'abs(float([o for o in objects if o["name"] == "ShoreTunnel"][0]["health"]) - 600.0) < 0.1'
# The tension counts deaths at the shore, not only on the water (a test copy: the local player's ships, shipyard, a Patriot
# next to it and a Humvee in its base are killed by script at 2 and 3 s; the run ends at 4 s, before Calm first lowers it).
mkdir -p "${USER_MAPS}/HormuzTension"
cp "${PROFILE}/tension-maps/${NAME}/${NAME}.endmap" "${USER_MAPS}/HormuzTension/HormuzTension.endmap"
PLAY_MAP="${USER_MAPS}/HormuzTension/HormuzTension.endmap" play HormuzTension 120 1 1
expect HormuzTension "the four ships, the shipyard, the Patriot next to it and the Humvee in the base died" \
    'all(any(l.startswith("TEST_MAP object_event event=object.did_die ") and " type=" + t + " " in l for l in lines) for t in ("EndShipBattleship", "EndShipTransport", "EndShipGunboat", "EndShipTank", "EndTechShipyard", "AmericaPatriotBattery", "AmericaVehicleHumvee"))'
expect HormuzTension "the tension rose by 140: 4 ships x 10 on the water, the shipyard and the Patriot x 50 on the shore, nothing for the base" \
    '"TEST_MAP trigger_variable name=TensionPoints value=140" in lines and "TEST_MAP trigger_variable name=TensionLevel value=1" in lines'
# The first shot (the owner's design of 08/12/2026): the first hit between two players in a counted area raises the oil
# price at once while the tension is at its minimum; not in a main base, not when the tension is already up. Three test
# copies; each run ends at 4 s, before the first "Oil price" (every 5 s) and the first "Calm" (every 10 s).
first_shot_map() {  # run name, test scripts (made with the map at the start: build_hormuz_map.py --copy)
    mkdir -p "${USER_MAPS}/$1"
    cp "${PROFILE}/$1-maps/${NAME}/${NAME}.endmap" "${USER_MAPS}/$1/$1.endmap"
}
DOZER_HIT='any(l.startswith("TEST_MAP object_event event=object.did_take_damage ") and " type=AmericaVehicleDozer " in l and " attacking_player=-1" not in l for l in lines) and not [l for l in lines if l.startswith("TEST_MAP object_event event=object.did_die ") and " type=AmericaVehicleDozer " in l]'
first_shot_map HormuzFirstShot first-shot-test.json
PLAY_MAP="${USER_MAPS}/HormuzFirstShot/HormuzFirstShot.endmap" play HormuzFirstShot 120 1 1
expect HormuzFirstShot "the computer's Ranger hit the local player's Dozer on the shore (object.did_take_damage, an attacking player) and did not kill it" \
    "${DOZER_HIT}"
expect HormuzFirstShot "the first hit raised the tension to level 1 at once: TensionPoints 100, TensionLevel 1, one radar event" \
    '"TEST_MAP trigger_variable name=TensionPoints value=100" in lines and "TEST_MAP trigger_variable name=TensionLevel value=1" in lines and len([l for l in lines if l.startswith("TEST_MAP radar_event ") and " type=INFORMATION " in l]) == 1'
expect HormuzFirstShot "the price is \$120 at 4 s, written by the first shot itself (the first \"Oil price\" comes at 5 s)" \
    'any(l.startswith("TEST_MAP deposit_amount type=TechOilDerrick amount=120 ") for l in lines)'
# The Ranger was given to the computer at frame 0: EA's frame 0 path of InGameUI::objectChangedTeam gave its capture
# (PublicTimer = No) a countdown, "MISSING: 'GUI:SpecialAbilityRangerCaptureBuilding': 0:15" (the owner's playtest of 08/12/2026).
expect HormuzFirstShot "the Ranger given to the computer at frame 0 has no countdown at the top right (its capture has no public timer)" \
    'not [l for l in lines if l.startswith("TEST_MAP superweapon_timer ") and " power=SpecialAbilityRangerCaptureBuilding " in l]'
first_shot_map HormuzFirstShotBase first-shot-base-test.json
PLAY_MAP="${USER_MAPS}/HormuzFirstShotBase/HormuzFirstShotBase.endmap" play HormuzFirstShotBase 120 1 1
expect HormuzFirstShotBase "the same hit inside the main base: the Dozer hit, not killed" "${DOZER_HIT}"
expect HormuzFirstShotBase "a hit inside the main base changes nothing: TensionPoints 0, TensionLevel 0, the price \$100" \
    '"TEST_MAP trigger_variable name=TensionPoints value=0" in lines and "TEST_MAP trigger_variable name=TensionLevel value=0" in lines and any(l.startswith("TEST_MAP deposit_amount type=TechOilDerrick amount=100 ") for l in lines)'
first_shot_map HormuzFirstShotLevel first-shot-level-test.json
PLAY_MAP="${USER_MAPS}/HormuzFirstShotLevel/HormuzFirstShotLevel.endmap" play HormuzFirstShotLevel 120 1 1
expect HormuzFirstShotLevel "three Patriots on the shore died, then the Dozer there was hit, not killed" \
    'len([l for l in lines if l.startswith("TEST_MAP object_event event=object.did_die ") and " type=AmericaPatriotBattery " in l]) == 3 and '"${DOZER_HIT}"
expect HormuzFirstShotLevel "a hit when the tension is already up resets nothing: TensionPoints 150 (not 100), TensionLevel 1" \
    '"TEST_MAP trigger_variable name=TensionPoints value=150" in lines and "TEST_MAP trigger_variable name=TensionLevel value=1" in lines'
# The owner's playtest of 07/12/2026: a USA Superweapon General computer (Medium, south-west) took no shipyard in 23 minutes:
# its stock scripts never built a Barracks. Our additions give it one, the capture upgrade and a shipyard capture team.
play HormuzSupW 9000 1 1 -testMapStart 3 -testMapAIFaction FactionAmericaSuperWeaponGeneral -testMapAIStart 1 \
    -testMapListObjects 'EndTechShipyard;SupW_AmericaBarracks'
expect HormuzSupW "the Superweapon General computer built a Barracks and took a shipyard on its shore (south)" \
    'len(of("SupW_AmericaBarracks", "player1")) >= 1 and any(o["y"] < 1750 for o in of("EndTechShipyard", "player1"))'
# The battleship's health and armor (the owner's decision of 11/12/2026 after his first let's play: 900, TankArmor; it was
# 120 and TruckArmor, one Red Guard sank it with 12 shots). A test copy: a computer's Red Guard shoots the local player's
# battleship from the shore for 9 s; every hit (TEST_MAP object_event object.did_take_damage of the ship by the Red
# Guard) takes 3.75 (15 x TankArmor's 25 % against SMALL_ARMS).
first_shot_map HormuzBattleshipArmor battleship-armor-test.json
PLAY_MAP="${USER_MAPS}/HormuzBattleshipArmor/HormuzBattleshipArmor.endmap" play HormuzBattleshipArmor 300 1 1 \
    -testMapListObjects 'EndShipBattleship;ChinaInfantryRedguard'
expect HormuzBattleshipArmor "the battleship has 900 health" \
    '[o["max_health"] for o in objects if o["name"] == "ArmorBattleship"] == ["900.0"]'
expect HormuzBattleshipArmor "each Red Guard hit takes 3.75 off it (TankArmor: SMALL_ARMS 25 %), 5 hits or more" \
    '(lambda ship, guard: (lambda hits: hits >= 5 and abs(900.0 - float(ship["health"]) - 3.75 * hits) < 0.01)(len([l for l in lines if l.startswith("TEST_MAP object_event event=object.did_take_damage ") and " id=" + ship["id"] + " " in l and " attacker=" + guard["id"] + " " in l])))([o for o in objects if o["name"] == "ArmorBattleship"][0], [o for o in objects if o["name"] == "ArmorRedguard"][0])'
# The owner's playtest of 11/12/2026 (replay playtest1.rep: Easy China Nuke General computer at the south-west start, he
# at the north-east one): the computer's Red Guards walked to the shore and stood there, across the water from him.
# Two causes, a test each. 1. A hunt: AIHuntState's PartitionFilterReachableTarget (06/12/2026) left out every unit whose
# locomotors are not exactly GROUND, so infantry (GROUND RUBBLE) still hunted across the water (a test copy: four Red
# Guards of a USA computer in the north-west base, whose own scripts never take Red Guards into a team, are told to hunt;
# the local player is only at the south-west start).
first_shot_map HormuzHunt hunt-test.json
PLAY_MAP="${USER_MAPS}/HormuzHunt/HormuzHunt.endmap" play HormuzHunt 1500 1 1 -testMapAIStart 2 -testMapAIFaction FactionAmerica \
    -testMapListObjects ChinaInfantryRedguard
expect HormuzHunt "Red Guards told to hunt with nothing they can reach stay in their base (they walked to the north shore)" \
    'len([o for o in objects if o["name"].startswith("HuntRedguard")]) == 4 and all(o["y"] > 2700 for o in objects if o["name"].startswith("HuntRedguard"))'
# 2. The invasion (shipyard/ai_additions.py) whose transport is lost before it lands: its idle script sent the infantry
# left on its own shore to the enemy's Command Center, i.e. to the nearest shore. A test copy (stranded-test.ini: every
# transport dies 30 s after it is made) with the playtest's setup; the computer's infantry must stay away from the water.
first_shot_map HormuzStranded stranded-test.json
PLAY_MAP="${USER_MAPS}/HormuzStranded/HormuzStranded.endmap" play HormuzStranded 12000 1 1 -testMapStart 3 \
    -testMapFaction FactionAmericaAirForceGeneral -testMapAIStart 1 -testMapAIFaction FactionChinaNukeGeneral \
    -testMapAIDifficulty easy -testMapListObjects 'Nuke_ChinaInfantryRedguard;EndShipTransport;EndTechShipyard'
expect HormuzStranded "the computer's invasions lost their transports on its own shore (2 or more died)" \
    'len([l for l in lines if l.startswith("TEST_MAP object_event event=object.did_die ") and " type=EndShipTransport " in l]) >= 2'
# The south coast (build_hormuz_map.py's SOUTH_COAST): no Red Guard of the computer within 100 units of it, on land,
# but its shipyard capture team beside a shipyard (within 250, as HormuzCaptureTeam): it captures the shipyard at the
# shore and stays by it (since 17/12/2026 it walks there on a hierarchical path and stands about 60 units nearer the
# water, at 2530,1141, than before).
expect HormuzStranded "no Red Guard of the computer stands at the water (all 100 or more inland of the south coast, but the capture team beside its shipyard)" \
    '(lambda yards, coast: [o for o in objects if o["player_name"] == "player1" and o["template"] == "Nuke_ChinaInfantryRedguard"] and all(o["y"] < min(y0 + (y1 - y0) * (o["x"] - x0) / (x1 - x0) for (x0, y0), (x1, y1) in zip(coast, coast[1:]) if x0 <= o["x"] <= x1) - 100 or ("END Shipyard Capture" in o["team"] and min(((o["x"] - y["x"]) ** 2 + (o["y"] - y["y"]) ** 2) ** 0.5 for y in yards) < 250) for o in objects if o["player_name"] == "player1" and o["template"] == "Nuke_ChinaInfantryRedguard" and o["contained"] == "no"))(of("EndTechShipyard"), [(-400, 1160), (0, 1160), (400, 1150), (800, 1190), (1150, 1250), (1450, 1360), (1750, 1420), (2050, 1360), (2350, 1250), (2700, 1190), (3100, 1150), (3500, 1160), (3900, 1160)])'
# The owner's online game of 13/12/2026 (against a Hard China Tank General computer through the bot host): two Red Guards
# of the computer's shipyard capture team walked to its shore and stood there for the rest of the game. Two causes, a test
# each. 1. A structure placed or finished a moment ago has no pathfinder zone yet (its cells get one at the next zone
# calculation, up to ZONE_UPDATE_FREQUENCY = 300 frames later) and the reachable checks of a hunt and of a capture hunt
# took it as reachable (the UI's quick check says yes then): the team's capture hunt chose his Power Plant, finished just
# before across the water. Test copies: Red Guards of a USA computer in the north-west base (as HormuzHunt, spawned at
# y 2950 and 2980) and a Power Plant the local player's Dozer builds on the south shore (-testMapBuild, as a click; a
# structure a script makes is no obstacle of the pathfinder). HormuzFreshHunt: the Dozer ordered at 0.5 s, a hunt
# (AIHuntState's PartitionFilterReachableTarget) at 1 s. HormuzFreshCapture: player1 researches the capture upgrade in a
# Barracks, its team hunts with the capture (CommandButtonHuntUpdate, a priority set with the Power Plant only) from 1 s,
# the capture is charged at about frame 2900 and the Dozer ordered at frame 3300. Before: the hunters 200 or more
# towards the water, the capturers at the north shore (731,2264); after: where they were made.
FRESH_STAY='(lambda guards, plants: len(plants) == 1 and len(guards) == GUARDS and all(o["y"] > 2900 for o in guards))([o for o in objects if o["name"].startswith("FreshRedguard")], [o for o in of("AmericaPowerPlant") if o["player_name"] != "player1" and o["y"] < 1000])'
first_shot_map HormuzFreshHunt fresh-hunt-test.json
PLAY_MAP="${USER_MAPS}/HormuzFreshHunt/HormuzFreshHunt.endmap" play HormuzFreshHunt 1500 1 1 -testMapAIStart 2 \
    -testMapAIFaction FactionAmerica -testMapListObjects 'ChinaInfantryRedguard;AmericaPowerPlant' \
    -testMapBuild 'FreshDozer,Command_ConstructAmericaPowerPlant,15,1000,500'
expect HormuzFreshHunt "Red Guards told to hunt just after a Power Plant was placed across the water stay where they were (they walked towards the water)" \
    "${FRESH_STAY/GUARDS/4}"
first_shot_map HormuzFreshCapture fresh-capture-test.json
PLAY_MAP="${USER_MAPS}/HormuzFreshCapture/HormuzFreshCapture.endmap" play HormuzFreshCapture 4800 1 1 -testMapAIStart 2 \
    -testMapAIFaction FactionAmerica -testMapListObjects 'ChinaInfantryRedguard;AmericaPowerPlant' \
    -testMapBuild 'FreshDozer,Command_ConstructAmericaPowerPlant,3300,1000,500'
expect HormuzFreshCapture "Red Guards hunting with their capture when a Power Plant is finished across the water stay where they were (they walked to the north shore)" \
    "${FRESH_STAY/GUARDS/2}"
# 2. The shipyard capture team (shipyard/ai_additions.py) captures shipyards only: its priority set's default priority is 0
# (it was 1, AttackPriorityInfo's: once both shipyards of its shore were its own, it went for his Power Plant). A test copy:
# the game's setup (Hard China Tank General at the south-east start, the local player across the strait) and an
# indestructible Power Plant of the local player on the computer's shore (1100,600). In 11500 frames (the computer's
# invasion takes the idle local player's Command Center at about 12200) the team takes both shipyards of its shore and
# stays at the last one; before, it was at the Power Plant (the stock tech capture team may take the Power Plant: EA's).
first_shot_map HormuzCaptureTeam capture-team-test.json
PLAY_MAP="${USER_MAPS}/HormuzCaptureTeam/HormuzCaptureTeam.endmap" play HormuzCaptureTeam 11500 1 1 -testMapStart 2 \
    -testMapAIStart 4 -testMapAIFaction FactionChinaTankGeneral -testMapAIDifficulty hard \
    -testMapListObjects 'Tank_ChinaInfantryRedguard;AmericaPowerPlant;EndTechShipyard'
expect HormuzCaptureTeam "the computer's shipyard capture team took both shipyards of its shore" \
    'sorted(o["name"] for o in of("EndTechShipyard", "player1")) == ["ShipyardSE", "ShipyardSW"]'
expect HormuzCaptureTeam "the shipyard capture team stays by a shipyard, not by the local player's Power Plant on its shore (it went there)" \
    '(lambda team, yards: team and all(min(((o["x"] - y["x"]) ** 2 + (o["y"] - y["y"]) ** 2) ** 0.5 for y in yards) < 250 for o in team))([o for o in objects if "END Shipyard Capture" in o["team"] and o["contained"] == "no"], of("EndTechShipyard"))'

play HormuzFour 3600 3 1 -testMapListObjects 'EndTechShipyard;EndShipTransport;EndShipGunboat;EndShipTank;EndShipBattleship'

# Every countdown shown in any run is of a power with a public timer, and its label is found (not MISSING).
bad_timers="$(grep -a -h "^TEST_MAP superweapon_timer " "${LOG_DIR}"/*.log | grep -v -E " public_timer=yes .* found=yes$")"
[[ -n "${bad_timers}" ]] && echo "${bad_timers}" | sed 's/^/  /'
check "every countdown shown in the runs has a public timer and its label found" "$([[ -z "${bad_timers}" ]]; echo $?)"

if [[ -n "${KEEP_MAPS:-}" ]]; then
    mkdir -p "${KEEP_MAPS}"
    cp "${MAP}" "${USER_MAPS}/HormuzNoShipyard/HormuzNoShipyard.endmap" "${KEEP_MAPS}/"
    echo "  map kept in ${KEEP_MAPS}"
fi
echo "  logic CRCs:"; sed 's/^/    /' "${LOG_DIR}/crc.txt"
echo "-- ${fail} failed"
exit "${fail}"
