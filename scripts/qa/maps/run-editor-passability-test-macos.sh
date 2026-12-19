#!/usr/bin/env bash
# Headless test (macOS): the END Editor's passability tools make walls and gaps the game's pathfinder uses, and
# its cliff texture tool writes cliff infos the game reads (END-TERRAIN-EDITOR-DESIGN.md, phase T5).
#
# Usage:
#   ./scripts/qa/maps/run-editor-passability-test-macos.sh [GeneralsXZH.app or END.app] [end-editor-cli]
#
# Driven the way an AI agent drives the editor: `end-editor-cli --serve` and curl, by text, nothing of the
# game's maps used (the map is generated; nothing from the game is written into the repository):
#   1. map.new "EditorPassability" (120 x 100 cells, border 30, base height 10, the default texture, 4 start
#      positions); on the flat ground a painted wall (terrain.passability rect impassable, x 580..610: no height
#      changed); a steep wall made with heights in the east (terrain.height, x 900..940, 40 high: cliffs by the
#      engine's rule) with a gap painted passable across it (terrain.passability rect passable); its texture
#      stretched (terrain.cliff_texture); a Passability brush stroke of the mouse commands (map.press, map.drag,
#      map.release) in the south, one undo step, and terrain.passability auto over a part of it; every command
#      one undo step, an undo and a redo; the read side says what it made: GET /map/terrain/at (the stored
#      bit and the rule's on the wall, on both sides of it, in the gap; the stretched cell's cliff info and
#      class), the snapshot's passability layer ('#' along the walls, painted_cells);
#   2. the game (-headless -testMap, 300 frames, seed 1, 3 AI opponents, -testMapCells on the painted wall, on
#      both sides of it, in the gap and on the steep wall beside it): it runs and ends "ok"; the pathfinder makes
#      the painted wall a cliff and both its sides clear (no height between them), the gap clear on steep ground,
#      the steep wall a cliff; the logic CRC line is printed (compare it across platforms).
# Logs: logs/editor-passability/, with a copy of the map made (EditorPassability.endmap: the same commands make
# the same bytes, so another platform can play it and compare the logic CRC line). Exit code: failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47816).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47816}"
FRAMES=300
AI=3
LOG_DIR="${PROJECT_ROOT}/logs/editor-passability"
# The points the game is asked about (world units): the painted wall's middle, 50 west and 60 east of it
# (beyond the cell the pathfinder adds around a cliff), the steep wall's west face in the gap's middle and 150
# south of it.
WALL="595,500"
WEST="545,500"
EAST="655,500"
GAP="895,500"
STEEP="895,350"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
SERVER=""
cleanup() {
    [[ -n "${SERVER}" ]] && kill "${SERVER}" 2>/dev/null
    rm -rf "${PROFILE}"
}
trap cleanup EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}"/*.endmap

fail=0
pass() { echo "PASS  $1"; }
failed() { echo "FAIL  $1"; fail=$((fail + 1)); }
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then pass "$1"; else failed "$1"; fi
}

"${CLI}" "${ZH_DATA}" --base "${GEN_DATA}" --db "${PROFILE}/store.sqlite" --serve "${PORT}" > "${LOG_DIR}/editor.log" 2>&1 &
SERVER=$!
A="http://127.0.0.1:${PORT}"
for _ in $(seq 1 120); do
    curl -s -m 2 "${A}/state" > /dev/null 2>&1 && break
    sleep 0.5
done
send() {  # one command line; prints the answer
    curl -s -m 300 -X POST "${A}/command" --data-binary "$1" | tee -a "${LOG_DIR}/agent.log"
    echo >> "${LOG_DIR}/agent.log"
}
json() {  # JSON on stdin, a Python expression of `j`
    python3 -I -c "import json, sys; j = json.load(sys.stdin); print($1)"
}
note() {  # the note after a command
    send "$1" | json 'j["state"]["editor"]["note"]'
}
undos() { curl -s "${A}/state" | json 'j["state"]["map"]["undo_count"]'; }
at() {  # x y -> (cliff, cliff by the rule)
    curl -s "${A}/map/terrain/at?x=$1&y=$2" | json '(j["point"]["cliff"], j["point"]["cliff_from_heights"])'
}

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
answer="$(send "$(printf 'map.new\tEditorPassability\t120\t100\t30\t10\t%s\t4' "${texture}")")"
target="${USER_MAPS}/EditorPassability/EditorPassability.endmap"
check "map.new EditorPassability: ready" "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready ]]; echo $?)"
first="$(undos)"

# The painted wall on flat ground: 3 cells wide (middles 585, 595, 605), from y 100 to 900.
text="$(note "$(printf 'terrain.passability\trect:580,100,610,900\timpassable')")"
check "terrain.passability rect impassable (the painted wall): ${text}" \
    "$([[ "${text}" == "Passability: impassable: 240 cells became impassable (cliff), 0 passable" ]]; echo $?)"
# The steep wall: 40 high, no feather (its sides are cliffs by the engine's rule), then a gap painted passable.
text="$(note "$(printf 'terrain.height\trect:900,100,940,900\tat_least\t40\t0')")"
check "terrain.height rect at_least 40 (the steep wall): ${text}" "$([[ "${text}" == *"became impassable (cliff)"* ]]; echo $?)"
text="$(note "$(printf 'terrain.passability\trect:880,470,960,530\tpassable')")"
check "terrain.passability rect passable (the gap across the steep wall): ${text}" \
    "$([[ "${text}" == "Passability: passable: 0 cells became impassable (cliff), "*" passable" ]]; echo $?)"
# The steep wall's texture stretched along its west face.
text="$(note "$(printf 'terrain.cliff_texture\t895,300')")"
check "terrain.cliff_texture on the steep wall: ${text}" "$([[ "${text}" == "Cliff texture: "*"stretched"* ]]; echo $?)"
# A Passability brush stroke of the mouse commands in the south (one undo step), then auto over its west half.
for command in "terrain.tool	passability" "terrain.passability_mode	impassable" "terrain.brush	square	30	0" \
    "map.press	200	60		" "map.drag	300	60" "map.drag	400	60"; do
    send "${command}" > /dev/null
done
text="$(note "map.release	")"
check "a Passability brush stroke (press, drag, release): ${text}" \
    "$([[ "${text}" == "Passability brush: impassable: "*" became impassable (cliff), 0 passable" ]]; echo $?)"
text="$(note "$(printf 'terrain.passability\trect:150,30,300,90\tauto')")"
check "terrain.passability auto over the stroke's west half: ${text}" \
    "$([[ "${text}" == "Passability by the engine's rule: 0 cells became impassable (cliff), "*" passable" ]]; echo $?)"
send "placement.object" > /dev/null
steps=$(( $(undos) - first ))
check "six edits, six undo steps (${steps})" "$([[ "${steps}" == 6 ]]; echo $?)"
send "map.undo" > /dev/null
send "map.redo" > /dev/null
check "an undo and a redo keep the steps" "$([[ $(( $(undos) - first )) == 6 ]]; echo $?)"

wall="$(at 595 500)"
west="$(at 545 500)"
east="$(at 655 500)"
gap="$(at 895 500)"
steep="$(at 895 350)"
stroke="$(at 350 60)"
undone="$(at 205 60)"
check "the painted wall: stored impassable, flat by the rule (${wall})" "$([[ "${wall}" == "(True, False)" ]]; echo $?)"
check "west of it: passable (${west})" "$([[ "${west}" == "(False, False)" ]]; echo $?)"
check "east of it: passable (${east})" "$([[ "${east}" == "(False, False)" ]]; echo $?)"
check "the gap: stored passable on steep ground (${gap})" "$([[ "${gap}" == "(False, True)" ]]; echo $?)"
check "the steep wall's face beside the gap: a cliff, stored and by the rule (${steep})" "$([[ "${steep}" == "(True, True)" ]]; echo $?)"
check "the brush stroke's east half: impassable (${stroke})" "$([[ "${stroke}" == "(True, False)" ]]; echo $?)"
check "its west half, back to the rule: passable (${undone})" "$([[ "${undone}" == "(False, False)" ]]; echo $?)"
stretched="$(curl -s "${A}/map/terrain/at?x=895&y=300" | json '(j["point"]["cliff_info_index"] > 0, j["point"]["cliff_texture_class"])')"
check "the stretched cell has a cliff info of the map's texture (${stretched})" "$([[ "${stretched}" == "(True, '${texture}')" ]]; echo $?)"
snapshot="$(curl -s "${A}/map/snapshot?layers=passability&grid=20")"
echo "${snapshot}" | json '"\n".join("  snapshot: " + r for r in reversed(j["snapshot"]["passability"]["rows"]))'
painted="$(json 'j["snapshot"]["passability"]["painted_cells"]' <<<"${snapshot}")"
check "GET /map/snapshot: ${painted} cells painted against the rule (the wall, the gap, the stroke)" \
    "$([[ "${painted}" -gt 240 ]]; echo $?)"
send "map.save_as	EditorPassability	replace" > /dev/null
cp "${target}" "${LOG_DIR}/EditorPassability.endmap"
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

log="${LOG_DIR}/EditorPassability.log"
( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -testMap "${target}" \
      -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapAI "${AI}" \
      -testMapCells "${WALL};${WEST};${EAST};${GAP};${STEEP}" ) > "${log}" 2>&1
echo "exit $?" >> "${log}"
grep -a -E "^TEST_MAP (start|ok|error|logic_crc|cell)" "${log}" | sed "s/^/  game: /"
line() { grep -a -E -q "$1" "${log}"; echo $?; }
cell() {  # point, type, ground locomotor
    line "^TEST_MAP cell x=${1%,*}.0 y=${1#*,}.0 cell=[0-9]+,[0-9]+ type=$2 .* ground_locomotor=$3 "
}
check "started as a skirmish of 4 positions with ${AI} AI" "$(line "^TEST_MAP start map='.*' mode=skirmish positions=4 .* ai=${AI} ")"
check "the map ran ${FRAMES} frames: ok" "$(line "^TEST_MAP ok frames=${FRAMES} mode=skirmish ")"
check "the pathfinder: the painted wall on flat ground is a cliff, no ground unit enters" "$(cell "${WALL}" cliff no)"
check "west of the painted wall: clear" "$(cell "${WEST}" clear yes)"
check "east of the painted wall: clear" "$(cell "${EAST}" clear yes)"
check "the gap painted passable across the steep wall: clear" "$(cell "${GAP}" clear yes)"
check "the steep wall beside the gap: a cliff" "$(cell "${STEEP}" cliff no)"
check "the logic CRC is printed" "$(line "^TEST_MAP logic_crc frame=${FRAMES} crc=[0-9A-F]{8}$")"

echo "-- ${fail} failed"
exit "${fail}"
