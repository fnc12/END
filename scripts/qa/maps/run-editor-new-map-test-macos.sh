#!/usr/bin/env bash
# Headless test (macOS): a map made from nothing with the END Editor's map.new is a skirmish map the
# game plays with AI opponents (END-TERRAIN-EDITOR-DESIGN.md, phase T1).
#
# Usage:
#   ./scripts/qa/maps/run-editor-new-map-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# Driven the way an AI agent drives the editor: `end-editor-cli --serve` and curl, by text, nothing of the
# game's maps used (the map is generated; nothing from the game is written into the repository):
#   1. GET /new_map and GET /terrain/textures give the defaults and a texture; map.new "EditorNewMap"
#      (120 x 100 cells, border 30, base height 10, that texture, 4 start positions) writes
#      <user Maps>/EditorNewMap/EditorNewMap.endmap; the read side says what it is: the map list's
#      name "EditorNewMap (4)", the four start positions as owners, the skirmish sides, the Default
#      Water at 7 with the ground above it (dry), every terrain chunk, a refused second map.new of the
#      same name; map.start moves start 2;
#   2. the game (-headless -testMap, 300 frames, seed 1, 3 AI opponents): it is started as a skirmish of
#      4 positions, lists it under that name, runs and ends "ok"; the AI players own objects (objects
#      besides the local player's); its logic CRC line is printed (compare it across platforms).
# Logs: logs/editor-new-map/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47813).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47813}"
FRAMES=300
AI=3
LOG_DIR="${PROJECT_ROOT}/logs/editor-new-map"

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
rm -f "${LOG_DIR}"/*.log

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

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
defaults="$(curl -s "${A}/new_map")"
texture="$(json 'j["new_map"]["texture"]' <<<"${defaults}")"
water="$(json 'j["new_map"]["water_height"]' <<<"${defaults}")"
check "GET /new_map: WorldBuilder's defaults (100 x 100, border 30, base 10), the Default Water at ${water}, texture ${texture}" \
    "$([[ "$(json '(j["new_map"]["width"], j["new_map"]["border"], j["new_map"]["base_height"])' <<<"${defaults}")" == "(100, 30, 10.0)" && "${water}" == 7 ]]; echo $?)"
listed="$(curl -s "${A}/terrain/textures?search=${texture}" | json '[t["available"] for t in j["textures"] if t["name"] == "'"${texture}"'"]')"
check "GET /terrain/textures lists ${texture}, its image in the game" "$([[ "${listed}" == "[True]" ]]; echo $?)"

answer="$(send "$(printf 'map.new\tEditorNewMap\t120\t100\t30\t10\t%s\t4' "${texture}")")"
target="${USER_MAPS}/EditorNewMap/EditorNewMap.endmap"
check "map.new: ready, saved as EditorNewMap.endmap" \
    "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready && -f "${target}" ]]; echo $?)"
properties="$(curl -s "${A}/map/properties")"
check "GET /map/properties: the list shows \"EditorNewMap (4)\" from map.str" \
    "$([[ "$(json '(j["properties"]["list_name"], j["properties"]["list_name_source"], j["properties"]["start_positions"])' <<<"${properties}")" == "('EditorNewMap (4)', 'map.str', 4)" ]]; echo $?)"
players="$(curl -s "${A}/map/players" | json '",".join(p["team"] for p in j["players"])')"
check "GET /map/players: the skirmish sides and the four start positions (${players})" \
    "$([[ "${players}" == team,teamPlyrCivilian,teamSkirmishAmerica,*,teamStart1,teamStart2,teamStart3,teamStart4 ]]; echo $?)"
polygons="$(curl -s "${A}/map/polygons" | json '[(p["name"], p["kind"], sorted(set(q[2] for q in p["points"]))) for p in j["polygon_triggers"]]')"
check "GET /map/polygons: the Default Water at ${water}" "$([[ "${polygons}" == "[('Default Water', 'water', [${water}])]" ]]; echo $?)"
point="$(curl -s "${A}/map/terrain/at?x=600&y=500" | json '(j["point"]["ground_height"], j["point"]["water"]["name"], j["point"]["water"]["underwater"])')"
check "GET /map/terrain/at in the middle: ground 10, in the Default Water, dry (${point})" \
    "$([[ "${point}" == "(10.0, 'Default Water', False)" ]]; echo $?)"
terrain="$(curl -s "${A}/map/terrain" | json '(j["terrain"]["width"], j["terrain"]["height"], j["terrain"]["border"], len(j["terrain"]["texture_classes"]), j["terrain"]["passability"]["stored_cliff_cells"])')"
check "GET /map/terrain: 180 x 160 samples, border 30, one texture class, no cliff (${terrain})" \
    "$([[ "${terrain}" == "(180, 160, 30, 1, 0)" ]]; echo $?)"
again="$(curl -s -X POST "${A}/command" --data-binary "$(printf 'map.new\tEditorNewMap\t120\t100\t30\t10\t%s\t4' "${texture}")")"
check "a second map.new of that name is refused (map_exists)" "$([[ "$(json 'j["error"]' <<<"${again}")" == error:map_exists ]]; echo $?)"
send "$(printf 'map.start\t2\t300,700')" > /dev/null
moved="$(curl -s "${A}/map/objects" | json '[(o["x"], o["y"]) for o in j["objects"] if o["start"] == 2]')"
check "map.start 2: moved to 300,700 (${moved})" "$([[ "${moved}" == "[(300.0, 700.0)]" ]]; echo $?)"
send "map.save_as	EditorNewMap	replace" > /dev/null
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

log="${LOG_DIR}/EditorNewMap.log"
( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -testMap "${target}" \
      -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapAI "${AI}" ) > "${log}" 2>&1
echo "exit $?" >> "${log}"
grep -a -E "^TEST_MAP (map_name|start|player|ok|error|logic_crc)" "${log}" | sed "s/^/  game: /"
line() { grep -a -E -q "$1" "${log}"; echo $?; }
check "the game lists it as \"EditorNewMap (4)\"" "$(line "^TEST_MAP map_name lookup='MAP:EditorNewMap' name='EditorNewMap \\(4\\)'")"
check "started as a skirmish of 4 positions with ${AI} AI" "$(line "^TEST_MAP start map='.*' mode=skirmish positions=4 .* ai=${AI} ")"
check "the map ran ${FRAMES} frames: ok" "$(line "^TEST_MAP ok frames=${FRAMES} mode=skirmish ")"
result="$(grep -a -E "^TEST_MAP ok " "${log}" | sed -E 's/.* objects=([0-9]+) local_objects=([0-9]+) .*/\1 \2/')"
read -r objects localObjects <<<"${result}"
check "the AI opponents own objects (${objects:-0} objects, ${localObjects:-0} the local player's)" \
    "$([[ -n "${objects}" && "${localObjects}" -gt 0 && "${objects}" -gt "${localObjects}" ]]; echo $?)"
check "the logic CRC is printed" "$(line "^TEST_MAP logic_crc frame=${FRAMES} crc=[0-9A-F]{8}$")"

echo "-- ${fail} failed"
exit "${fail}"
