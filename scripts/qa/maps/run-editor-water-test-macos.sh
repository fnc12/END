#!/usr/bin/env bash
# Headless test (macOS): a water area made in the END Editor is water for the game's pathfinder:
# a ground unit cannot go there (CELL_WATER), a ship can (END-TERRAIN-EDITOR-DESIGN.md, phase T4).
#
# Usage:
#   ./scripts/qa/maps/run-editor-water-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# Driven the way an AI agent drives the editor: `end-editor-cli --serve` and curl, by text. From a
# stock map of the game's MapsZH.big (Tournament Desert; nothing from the game is written into the
# repository):
#   1. a square of 200 x 200 units with no object near it is found from GET /map/objects, its highest
#      ground read from GET /map/terrain/at; water.area "Sea" over it 5 units above that ground;
#      GET /map/terrain/at in the middle names Sea, under water, outside it none; GET /map/snapshot
#      counts its cells under water;
#   2. map.save as an END map into the user Maps folder of a throwaway profile, then the game
#      (-headless -testMap, 60 frames, seed 1, -testMapCells with the middle of the sea and a point
#      outside it): in the sea the pathfinder's cell is water, under the water area Sea at its height,
#      a GROUND locomotor may not enter it and a WATER one may; outside it is clear ground, a GROUND
#      locomotor may enter and a WATER one may not. The editor's answer and the game's agree.
# Logs: logs/editor-water/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47812).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47812}"
FRAMES=60
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
LOG_DIR="${PROJECT_ROOT}/logs/editor-water"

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
mkdir -p "${USER_MAPS}/EditorWater" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }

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
    curl -s -m 120 -X POST "${A}/command" --data-binary "$1" | tee -a "${LOG_DIR}/agent.log"
    echo >> "${LOG_DIR}/agent.log"
}
json() {  # JSON on stdin, a Python expression of `j`
    python3 -I -c "import json, sys; j = json.load(sys.stdin); print($1)"
}

answer="$(send "$(printf 'map.open\t%s' "${PROFILE}/stock.map")")"
check "the agent opened the map" "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready ]]; echo $?)"

# 1. A clear square: no object within 60 units of it, inside the playable area.
square="$(curl -s "${A}/map/objects" > "${PROFILE}/objects.json"; curl -s "${A}/map/snapshot" | python3 -I -c '
import json, sys
info = json.load(sys.stdin)["snapshot"]["info"]
objects = json.load(open(sys.argv[1]))["objects"]
x1, y1 = info["playable"][2], info["playable"][3]
best = None
for x in range(300, int(x1) - 500, 50):
    for y in range(300, int(y1) - 500, 50):
        near = min((max(abs(o["x"] - (x + 100)), abs(o["y"] - (y + 100))) for o in objects), default=1e9)
        if near > 160 and (best is None or near > best[0]):
            best = (near, x, y)
print("" if best is None else "%d %d" % (best[1], best[2]))
' "${PROFILE}/objects.json")"
read -r x0 y0 <<<"${square}"
check "a clear 200 x 200 square found at ${x0},${y0}" "$([[ -n "${x0}" ]]; echo $?)"
x1=$((x0 + 200)); y1=$((y0 + 200))
highest=0
for x in $(seq "${x0}" 10 "${x1}"); do
    for y in $(seq "${y0}" 20 "${y1}"); do
        g="$(curl -s "${A}/map/terrain/at?x=${x}&y=${y}" | json 'j["point"]["ground_height"]')"
        highest="$(python3 -I -c "print(max(${highest}, ${g}))")"
    done
done
height="$(python3 -I -c "import math; print(int(math.floor(${highest} + 5 + 0.5)))")"
echo "  highest ground in the square ${highest}, the sea at ${height}"
answer="$(send "$(printf 'water.area\tSea\t%s\trect:%s,%s,%s,%s' "${height}" "${x0}" "${y0}" "${x1}" "${y1}")")"
check "water.area Sea: the answer names it" "$([[ "$(json 'j.get("polygon_trigger", 0) > 0' <<<"${answer}")" == True ]]; echo $?)"
listed="$(curl -s "${A}/map/polygons?search=Sea")"
check "GET /map/polygons: Sea is water, its 4 points at ${height}" \
    "$([[ "$(json '[(p["kind"], len(p["points"]), sorted(set(q[2] for q in p["points"]))) for p in j["polygon_triggers"] if p["name"] == "Sea"]' <<<"${listed}")" == "[('water', 4, [${height}])]" ]]; echo $?)"
mx=$((x0 + 100)); my=$((y0 + 100))
ox=$((x0 - 60)); oy=$((y0 + 100))
inside="$(curl -s "${A}/map/terrain/at?x=${mx}.5&y=${my}.5" | json '(j["point"]["water"] or {}).get("name"), (j["point"]["water"] or {}).get("underwater")')"
outside="$(curl -s "${A}/map/terrain/at?x=${ox}.5&y=${oy}.5" | json 'j["point"]["water"]')"
check "GET /map/terrain/at in the middle: Sea, under water (${inside})" "$([[ "${inside}" == "Sea True" ]]; echo $?)"
groundInside="$(curl -s "${A}/map/terrain/at?x=${mx}.5&y=${my}.5" | json '"%.3f" % j["point"]["ground_height"]')"
groundOutside="$(curl -s "${A}/map/terrain/at?x=${ox}.5&y=${oy}.5" | json '"%.3f" % j["point"]["ground_height"]')"
check "GET /map/terrain/at outside it: no water (${outside})" "$([[ "${outside}" == None ]]; echo $?)"
cells="$(curl -s "${A}/map/snapshot?layers=water" | json '[a["cells_under_water"] for a in j["snapshot"]["water"]["areas"] if a["name"] == "Sea"][0]')"
# 20 x 20 cells inside, and the ring of cells with a corner on the square's edge.
check "GET /map/snapshot: the sea's cells under water (${cells}, 400 to 441)" "$([[ "${cells}" -ge 400 && "${cells}" -le 441 ]]; echo $?)"

# 2. Saved as an END map; the game's pathfinder at the two points.
target="${USER_MAPS}/EditorWater/EditorWater.endmap"
send "$(printf 'map.save\t%s' "${target}")" > /dev/null
check "saved as ${target##*/}" "$([[ -f "${target}" ]]; echo $?)"
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

log="${LOG_DIR}/EditorWater.log"
( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -testMap "${target}" \
      -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapCells "${mx}.5,${my}.5;${ox}.5,${oy}.5" ) > "${log}" 2>&1
echo "exit $?" >> "${log}"
grep -a -E "^TEST_MAP (ok|error|cell|logic_crc)" "${log}" | sed "s/^/  game: /"
line() { grep -a -E -q "$1" "${log}"; echo $?; }
check "the map ran" "$(line "^TEST_MAP ok frames=${FRAMES} ")"
check "in the sea: a water cell under Sea at ${height}, no GROUND locomotor, a WATER one may" \
    "$(line "^TEST_MAP cell x=${mx}.5 y=${my}.5 cell=[0-9]+,[0-9]+ type=water ground_z=[0-9.]+ water='Sea' water_z=${height}.000 underwater=yes ground_locomotor=no water_locomotor=yes$")"
check "outside it: clear ground, a GROUND locomotor may, a WATER one not" \
    "$(line "^TEST_MAP cell x=${ox}.5 y=${oy}.5 cell=[0-9]+,[0-9]+ type=clear ground_z=[0-9.]+ water='-' water_z=0.000 underwater=no ground_locomotor=yes water_locomotor=no$")"
# The editor's ground (bilinear) and the game's (its triangles) at the two points: within a step.
for pair in "${mx}.5 ${my}.5 ${groundInside}" "${ox}.5 ${oy}.5 ${groundOutside}"; do
    read -r px py editorGround <<<"${pair}"
    gameGround="$(grep -a -o -E "^TEST_MAP cell x=${px} y=${py} .* ground_z=[0-9.]+" "${log}" | sed 's/.*ground_z=//')"
    check "the ground at ${px},${py}: the editor's ${editorGround}, the game's ${gameGround:-none}" \
        "$(python3 -I -c "import sys; sys.exit(0 if '${gameGround}' and abs(${editorGround} - float('${gameGround:-0}')) <= 0.625 else 1)"; echo $?)"
done

echo "-- ${fail} failed"
exit "${fail}"
