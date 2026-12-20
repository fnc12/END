#!/usr/bin/env bash
# Headless test (macOS): the END Editor's texture tools paint a map the game reads and plays
# (END-TERRAIN-EDITOR-DESIGN.md, phase T3).
#
# Usage:
#   ./scripts/qa/maps/run-editor-textures-test-macos.sh [GeneralsXZH.app or END.app] [end-editor-cli]
#
# Driven the way an AI agent drives the editor: `end-editor-cli --serve` and curl, by text, nothing of the
# game's maps used (the map is generated; nothing from the game is written into the repository):
#   1. map.new "EditorTextures" (120 x 100 cells, border 30, base height 10, the default texture, 4 start
#      positions); textures of Terrain.ini the game has (GET /terrain/textures: the first three available
#      ones that are not the default and not BlendEdges, and one with RestrictConstruction when there is one):
#      a disc and a rectangle painted (terrain.paint, the edges blended), a road of the restricted texture
#      (path), a disc painted without blends then blended (terrain.blend), a region filled (terrain.fill);
#      every command one undo step, an undo and a redo; the read side says what it made: GET /map/terrain/at
#      (the texture, the blend over the disc's edge, RestrictConstruction on the road), the snapshot's textures
#      layer (every class painted in its legend);
#   2. saved (the tables optimized), opened again: the same textures at the same points;
#   3. the game (-headless -testMap, 300 frames, seed 1, 3 AI opponents): it reads the BlendTileData tables
#      (a broken record would stop the load) and ends "ok"; the logic CRC line is printed (compare it across
#      platforms with the map copied from the logs).
# Logs: logs/editor-textures/, with a copy of the map made (EditorTextures.endmap). Exit code: failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47815).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47815}"
FRAMES=300
AI=3
LOG_DIR="${PROJECT_ROOT}/logs/editor-textures"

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
undos() { curl -s "${A}/state" | json 'j["state"]["map"]["undo_count"]'; }
at() {  # x y -> (ground, cliff, cliff by the rule)
    curl -s "${A}/map/terrain/at?x=$1&y=$2" | json '(j["point"]["ground_height"], j["point"]["cliff"], j["point"]["cliff_from_heights"])'
}

texture_at() {  # x y -> (texture, blend texture, restrict construction)
    curl -s "${A}/map/terrain/at?x=$1&y=$2" | json '(j["point"]["texture_class"], j["point"]["blend_texture_class"], j["point"]["restrict_construction"])'
}

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
# The textures to paint with: the first three the game has an image of (not the default, not BlendEdges), and
# one with RestrictConstruction.
for _ in $(seq 1 120); do  # the palette's swatches are read after the game opened; the names are there at once
    [[ "$(curl -s "${A}/terrain/textures" | json 'len(j["textures"])')" -gt 0 ]] && break
    sleep 0.5
done
textures="$(curl -s "${A}/terrain/textures" | json '" ".join([t["name"] for t in j["textures"] if t["available"] and not t["blend_edges"] and not t["restrict_construction"] and t["name"] != "'"${texture}"'"][:3])')"
read -r first second third <<<"${textures}"
restricted="$(curl -s "${A}/terrain/textures" | json 'next((t["name"] for t in j["textures"] if t["available"] and not t["blend_edges"] and t["restrict_construction"]), "")')"
[[ -z "${restricted}" ]] && restricted="${third}"
echo "  textures: base ${texture}, painted ${first} ${second} ${third}, road ${restricted}"
answer="$(send "$(printf 'map.new\tEditorTextures\t120\t100\t30\t10\t%s\t4' "${texture}")")"
target="${USER_MAPS}/EditorTextures/EditorTextures.endmap"
check "map.new EditorTextures: ready" "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready ]]; echo $?)"
steps_first="$(undos)"

note() { json 'j["state"]["editor"]["note"]'; }
n="$(send "$(printf 'terrain.paint\tdisc:300,500,150\t%s' "${first}")" | note)"
check "terrain.paint disc ${first}: ${n}" "$([[ "${n}" == "Paint ${first}: "*"texture class ${first} added"* ]]; echo $?)"
n="$(send "$(printf 'terrain.paint\trect:700,150,1000,400\t%s' "${second}")" | note)"
check "terrain.paint rect ${second}: ${n}" "$([[ "${n}" == "Paint ${second}: "* ]]; echo $?)"
n="$(send "$(printf 'terrain.paint\tpath:40;100,900;1100,900\t%s' "${restricted}")" | note)"
check "terrain.paint path (a road) ${restricted}: ${n}" "$([[ "${n}" == "Paint ${restricted}: "* ]]; echo $?)"
n="$(send "$(printf 'terrain.paint\tdisc:800,650,100\t%s\tnone' "${third}")" | note)"
check "terrain.paint disc ${third} without blends: ${n}" "$([[ "${n}" == *" 0 more blended"* ]]; echo $?)"
n="$(send "$(printf 'terrain.blend\t800,650')" | note)"
check "terrain.blend at its middle: ${n}" "$([[ "${n}" == "Blend edges: "* && "${n}" != *" 0 more blended"* ]]; echo $?)"
n="$(send "$(printf 'terrain.fill\t850,250\t%s' "${first}")" | note)"
check "terrain.fill the rectangle with ${first}: ${n}" "$([[ "${n}" == "Fill ${first}: "* ]]; echo $?)"
steps=$(( $(undos) - steps_first ))
check "six texture commands, six undo steps (${steps})" "$([[ "${steps}" == 6 ]]; echo $?)"
send "map.undo" > /dev/null
check "undone: the rectangle is ${second} again ($(texture_at 850 250))" "$([[ "$(texture_at 850 250)" == "('${second}', "* ]]; echo $?)"
send "map.redo" > /dev/null
check "an undo and a redo keep the steps" "$([[ $(( $(undos) - steps_first )) == 6 ]]; echo $?)"

disc="$(texture_at 300 500)"
edge="$(texture_at 455 505)"
road="$(texture_at 600 902)"
filled="$(texture_at 850 250)"
plain="$(texture_at 1100 50)"
check "the disc's middle is ${first} (${disc})" "$([[ "${disc}" == "('${first}', '', "* ]]; echo $?)"
check "just outside the disc ${first} is blended over the base (${edge})" "$([[ "${edge}" == "('${texture}', '${first}', "* ]]; echo $?)"
check "the road is ${restricted} (${road})" "$([[ "${road}" == "('${restricted}', "* ]]; echo $?)"
check "the filled rectangle is ${first} (${filled})" "$([[ "${filled}" == "('${first}', "* ]]; echo $?)"
check "elsewhere the base ${texture} (${plain})" "$([[ "${plain}" == "('${texture}', '', False)" ]]; echo $?)"
snapshot="$(curl -s "${A}/map/snapshot?layers=textures&grid=5")"
echo "${snapshot}" | json '"\n".join("  snapshot: " + r for r in reversed(j["snapshot"]["textures"]["rows"]))'
echo "${snapshot}" | json '"\n".join("  legend: %s %s %d cells%s" % (k["key"], k["name"], k["cells"], " RestrictConstruction" if k["restrict_construction"] else "") for k in j["snapshot"]["textures"]["legend"])'
legend="$(json '" ".join(sorted(k["name"] for k in j["snapshot"]["textures"]["legend"]))' <<<"${snapshot}")"
check "GET /map/snapshot's textures legend: ${legend}" \
    "$([[ " ${legend} " == *" ${first} "* && " ${legend} " == *" ${restricted} "* && " ${legend} " == *" ${third} "* ]]; echo $?)"
before="${disc} ${edge} ${road} ${filled} ${plain}"
send "map.save_as	EditorTextures	replace" > /dev/null
send "$(printf 'map.open\t%s' "${target}")" > /dev/null
for _ in $(seq 1 60); do
    [[ "$(curl -s "${A}/state" | json 'j["state"]["map"]["state"]')" == ready ]] && break
    sleep 0.5
done
after="$(texture_at 300 500) $(texture_at 455 505) $(texture_at 600 902) $(texture_at 850 250) $(texture_at 1100 50)"
check "saved (optimized) and opened again: the same textures at the same points" "$([[ "${after}" == "${before}" ]]; echo $?)"
classes="$(curl -s "${A}/map/terrain" | json '" ".join(c["name"] + ":" + str(c["first_tile"]) for c in j["terrain"]["texture_classes"])')"
echo "  saved texture classes: ${classes}"
cp "${target}" "${LOG_DIR}/EditorTextures.endmap"
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

log="${LOG_DIR}/EditorTextures.log"
( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -testMap "${target}" \
      -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapAI "${AI}" ) > "${log}" 2>&1
echo "exit $?" >> "${log}"
grep -a -E "^TEST_MAP (start|ok|error|logic_crc)" "${log}" | sed "s/^/  game: /"
line() { grep -a -E -q "$1" "${log}"; echo $?; }
check "started as a skirmish of 4 positions with ${AI} AI" "$(line "^TEST_MAP start map='.*' mode=skirmish positions=4 .* ai=${AI} ")"
check "the map ran ${FRAMES} frames: ok" "$(line "^TEST_MAP ok frames=${FRAMES} mode=skirmish ")"
check "the logic CRC is printed" "$(line "^TEST_MAP logic_crc frame=${FRAMES} crc=[0-9A-F]{8}$")"

echo "-- ${fail} failed"
exit "${fail}"
