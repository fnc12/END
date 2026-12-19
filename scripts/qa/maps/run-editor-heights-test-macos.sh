#!/usr/bin/env bash
# Headless test (macOS): the END Editor's height tools make ground the game plays on and paths over like the
# editor says (END-TERRAIN-EDITOR-DESIGN.md, phase T2).
#
# Usage:
#   ./scripts/qa/maps/run-editor-heights-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# Driven the way an AI agent drives the editor: `end-editor-cli --serve` and curl, by text, nothing of the
# game's maps used (the map is generated; nothing from the game is written into the repository):
#   1. map.new "EditorHeights" (120 x 100 cells, border 30, base height 10, the default texture, 4 start
#      positions); hills (terrain.height disc at_least with a feather, terrain.smooth), a cliff wall
#      (terrain.height rect at_least 40, no feather: its sides are cliffs by the engine's rule), a ramp up
#      onto it (terrain.ramp) and a coarse relief (terrain.heights); every shape one undo step, an undo
#      and a redo; the read side says what it made: GET /map/terrain/at on the wall's side (a cliff, the
#      stored bit and the rule), on top of it and on the ramp (passable), GET /map/snapshot's heights and
#      passability ('#' along the wall);
#   2. the game (-headless -testMap, 300 frames, seed 1, 3 AI opponents, -testMapCells on the wall's side,
#      on its top, on the ramp and on a hill): it runs and ends "ok", the pathfinder's cells are what the
#      editor said (cliff where the bit is set, clear on the top, the ramp and the hill), the ground's
#      height the editor's; the logic CRC line is printed (compare it across platforms).
# Logs: logs/editor-heights/, with a copy of the map made (EditorHeights.endmap: the same commands make the same bytes,
# so another platform can play it and compare the logic CRC line). Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47814).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47814}"
FRAMES=300
AI=3
LOG_DIR="${PROJECT_ROOT}/logs/editor-heights"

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

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
answer="$(send "$(printf 'map.new\tEditorHeights\t120\t100\t30\t10\t%s\t4' "${texture}")")"
target="${USER_MAPS}/EditorHeights/EditorHeights.endmap"
check "map.new EditorHeights: ready" "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready ]]; echo $?)"
first="$(undos)"

# Hills: an island-like rise that cuts nothing (at_least), softened.
note="$(send "$(printf 'terrain.height\tdisc:300,500,120\tat_least\t25\t100')" | json 'j["state"]["editor"]["note"]')"
check "terrain.height disc at_least 25: ${note}" "$([[ "${note}" == Height:* ]]; echo $?)"
send "$(printf 'terrain.height\tdisc:900,250,80\tat_least\t30\t120')" > /dev/null
send "$(printf 'terrain.smooth\tdisc:300,500,200\t1\t2')" > /dev/null
# The cliff wall: 40 high (64 steps over the base 10), 40 wide, from y 100 to 900 at x 580..620; no feather,
# so its sides rise 30 world units inside one cell (more than 9.8: cliffs).
note="$(send "$(printf 'terrain.height\trect:580,100,620,900\tat_least\t40\t0')" | json 'j["state"]["editor"]["note"]')"
check "terrain.height rect at_least 40 (the wall): ${note}" "$([[ "${note}" == *"became impassable (cliff)"* ]]; echo $?)"
# A ramp from the ground west of the wall up onto it, 60 wide, at y 700.
note="$(send "$(printf 'terrain.ramp\t460,700\t600,700,40\t60')" | json 'j["state"]["editor"]["note"]')"
check "terrain.ramp onto the wall: ${note}" "$([[ "${note}" == Ramp:* ]]; echo $?)"
# A coarse relief in the south-east: 3 x 3 values 100 apart.
send "$(printf 'terrain.heights\t800,600\t100\t3\t3\t10,15,20,12,18,22,10,14,16')" > /dev/null
steps=$(( $(undos) - first ))
check "six shape commands, six undo steps (${steps})" "$([[ "${steps}" == 6 ]]; echo $?)"
send "map.undo" > /dev/null
send "map.redo" > /dev/null
check "an undo and a redo keep the steps" "$([[ $(( $(undos) - first )) == 6 ]]; echo $?)"

side="$(at 575 300)"
top="$(at 600 300)"
ramp="$(at 540 705)"
hill="$(at 300 500)"
check "the wall's west side is a cliff, stored and by the rule (${side})" "$([[ "${side}" == *", True, True)" ]]; echo $?)"
check "the wall's top is 40 and passable (${top})" "$([[ "${top}" == "(40.0, False, False)" ]]; echo $?)"
check "the ramp is passable (${ramp})" "$([[ "${ramp}" == *", False, False)" ]]; echo $?)"
check "the hill is 25 high, passable (${hill})" "$([[ "${hill}" == "(25.0, False, False)" ]]; echo $?)"
snapshot="$(curl -s "${A}/map/snapshot?layers=heights,passability&grid=20")"
echo "${snapshot}" | json '"\n".join("  snapshot: " + r for r in reversed(j["snapshot"]["passability"]["rows"]))'
cliffs="$(json 'j["snapshot"]["passability"]["cliff_cells"]' <<<"${snapshot}")"
highest="$(json 'max(j["snapshot"]["heights"]["highest"])' <<<"${snapshot}")"
check "GET /map/snapshot: ${cliffs} cliff cells along the wall, the highest ground ${highest}" \
    "$([[ "${cliffs}" -gt 100 && "${highest}" == 40.0 ]]; echo $?)"
send "map.save_as	EditorHeights	replace" > /dev/null
cp "${target}" "${LOG_DIR}/EditorHeights.endmap"
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

log="${LOG_DIR}/EditorHeights.log"
( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -testMap "${target}" \
      -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapAI "${AI}" \
      -testMapCells "575,300;605,300;540,705;300,500" ) > "${log}" 2>&1
echo "exit $?" >> "${log}"
grep -a -E "^TEST_MAP (start|ok|error|logic_crc|cell)" "${log}" | sed "s/^/  game: /"
line() { grep -a -E -q "$1" "${log}"; echo $?; }
check "started as a skirmish of 4 positions with ${AI} AI" "$(line "^TEST_MAP start map='.*' mode=skirmish positions=4 .* ai=${AI} ")"
check "the map ran ${FRAMES} frames: ok" "$(line "^TEST_MAP ok frames=${FRAMES} mode=skirmish ")"
check "the pathfinder: the wall's side is a cliff, no ground unit enters" \
    "$(line "^TEST_MAP cell x=575.0 y=300.0 cell=[0-9]+,[0-9]+ type=cliff .* ground_locomotor=no ")"
check "the wall's top: clear, ground 40" \
    "$(line "^TEST_MAP cell x=605.0 y=300.0 cell=[0-9]+,[0-9]+ type=clear ground_z=40.000 .* ground_locomotor=yes ")"
check "the ramp: clear, a ground unit may go there" \
    "$(line "^TEST_MAP cell x=540.0 y=705.0 cell=[0-9]+,[0-9]+ type=clear .* ground_locomotor=yes ")"
check "the hill: clear, ground 25" \
    "$(line "^TEST_MAP cell x=300.0 y=500.0 cell=[0-9]+,[0-9]+ type=clear ground_z=25.000 .* ground_locomotor=yes ")"
check "the logic CRC is printed" "$(line "^TEST_MAP logic_crc frame=${FRAMES} crc=[0-9A-F]{8}$")"

echo "-- ${fail} failed"
exit "${fail}"
