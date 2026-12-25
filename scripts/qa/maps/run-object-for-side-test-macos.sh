#!/usr/bin/env bash
# Headless test (macOS): map objects for one side (objectForSide). A map object owned by a start position
# ("teamStart<N>") with objectForSide is created only when the player who starts at N is of that side
# (Core/GameEngine/Include/Common/StartPositionSideRule.h); one without it is created for every side.
#
# Usage:
#   ./scripts/qa/maps/run-object-for-side-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# Driven the way an AI agent drives the editor: `end-editor-cli --serve` and curl, by text, nothing of the
# game's maps used (the map is generated; nothing from the game is written into the repository):
#   1. map.new "ObjectForSide" (2 start positions); at start position 2 three variants of one building drawn over
#      each other, each for one side (America, China, GLA: selection.property objectForSide), and one building
#      for every side; at start position 1 one building for America and one for China; the read side says each
#      object's side; view.side China hides the others' variants (GET /map/objects hidden, GET /state side_shown)
#      and select all leaves them out; view.side with no side shows all again;
#   2. the game (-headless -testMap, seed 1, the local player America at start 1, one AI at start 2), once with
#      the AI as each of America, China and GLA: the AI has only its own side's variant and the building for every
#      side, the local player only the American building of start 1; the result line counts 3 objects given and
#      3 left out.
# Logs: logs/object-for-side/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47814).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47814}"
FRAMES=30
LOG_DIR="${PROJECT_ROOT}/logs/object-for-side"
# The variants of start position 2, by side, and the building of start position 2 for every side.
SIDES=(America China GLA)
variant() { echo "$1Barracks"; }  # America: AmericaBarracks (bash 3.2 has no associative arrays)
EVERY_SIDE=AmericaPowerPlant
# Start position 1 (the local player, America): one building for America, one for China.
LOCAL_AMERICA=AmericaWarFactory
LOCAL_CHINA=ChinaWarFactory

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
objects() { curl -s "${A}/map/objects"; }

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
for template in $(variant America) $(variant China) $(variant GLA) "${EVERY_SIDE}" "${LOCAL_AMERICA}" "${LOCAL_CHINA}"; do
    known="$(curl -s "${A}/templates?search=${template}" | json '"'"${template}"'" in [t["name"] for t in j["templates"]]')"
    check "the game has ${template}" "$([[ "${known}" == True ]]; echo $?)"
done
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
answer="$(send "$(printf 'map.new\tObjectForSide\t160\t120\t30\t10\t%s\t2' "${texture}")")"
target="${USER_MAPS}/ObjectForSide/ObjectForSide.endmap"
check "map.new: ready, 2 start positions" \
    "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready && -f "${target}" ]]; echo $?)"
# place <template> <start> <side or "">: placed at that start position, owned by it, for that side.
place() {
    local template="$1" start="$2" side="$3" at id
    at="$(objects | json '" ".join(str(o[k]) for o in j["objects"] if o["start"] == '"${start}"' for k in ("x", "y"))')"
    read -r x y <<<"${at}"
    send "$(printf 'map.place\t%s\t%s\t%s\t0\tteamStart%s' "${template}" "$(python3 -c "print(${x} + 60)")" "${y}" "${start}")" > /dev/null
    id="$(objects | json 'max(o["id"] for o in j["objects"] if o["template"] == "'"${template}"'")')"
    send "$(printf 'selection.set\t%s' "${id}")" > /dev/null
    if [[ -n "${side}" ]]; then
        send "$(printf 'selection.property\tobjectForSide\tstring\t%s' "${side}")" > /dev/null
    fi
}
for side in "${SIDES[@]}"; do
    place "$(variant "${side}")" 2 "${side}"
done
place "${EVERY_SIDE}" 2 ""
place "${LOCAL_AMERICA}" 1 America
place "${LOCAL_CHINA}" 1 China
placed="$(objects | json 'sorted((o["template"], o["owner"], o["side"]) for o in j["objects"] if o["kind"] != "waypoint")')"
check "GET /map/objects: each building's start position and side (${placed})" \
    "$([[ "${placed}" == "[('$(variant America)', 'teamStart2', 'America'), ('${EVERY_SIDE}', 'teamStart2', ''), ('${LOCAL_AMERICA}', 'teamStart1', 'America'), ('$(variant China)', 'teamStart2', 'China'), ('${LOCAL_CHINA}', 'teamStart1', 'China'), ('$(variant GLA)', 'teamStart2', 'GLA')]" ]]; echo $?)"

# The editor's side filter, as an agent uses it.
send "$(printf 'view.side\tChina')" > /dev/null
shown="$(curl -s "${A}/state" | json 'j["state"]["editor"]["side_shown"]')"
check "view.side China: GET /state says side_shown China" "$([[ "${shown}" == China ]]; echo $?)"
hidden="$(objects | json 'sorted(o["template"] for o in j["objects"] if o["hidden"])')"
check "view.side China: the objects for America and GLA are hidden (${hidden})" \
    "$([[ "${hidden}" == "['$(variant America)', '${LOCAL_AMERICA}', '$(variant GLA)']" ]]; echo $?)"
send "edit.select_all" > /dev/null
selected="$(curl -s "${A}/map/selection" | json 'len(j["ids"])')"
total="$(objects | json 'len(j["objects"])')"
check "select all leaves the hidden ones out (${selected} of ${total})" "$([[ "${selected}" == "$((total - 3))" ]]; echo $?)"
send "$(printf 'view.side\t')" > /dev/null
hidden="$(objects | json 'sum(1 for o in j["objects"] if o["hidden"])')"
check "view.side with no side: nothing hidden" "$([[ "${hidden}" == 0 ]]; echo $?)"
send "map.save_as	ObjectForSide	replace" > /dev/null
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

line() { grep -a -E -q "$2" "$1"; echo $?; }
for side in "${SIDES[@]}"; do
    log="${LOG_DIR}/ai-${side}.log"
    faction="Faction${side}"
    listed="$(printf '%s;' $(variant America) $(variant China) $(variant GLA) "${EVERY_SIDE}" "${LOCAL_AMERICA}" "${LOCAL_CHINA}")"
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${target}" \
          -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 1 \
          -testMapAIFaction "${faction}" -testMapAIStart 2 -testMapListObjects "${listed%;}" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^TEST_MAP (start|ok|error)" "${log}" | sed "s/^/  game (AI ${side}): /"
    # The map's buildings stand finished from frame 0; the computer player's own ones it starts
    # building in these frames are under construction (health below max_health), so they are left out.
    grep -a -E "^TEST_MAP list_object .* health=([0-9.]+) max_health=\1 " "${log}" > "${log}.placed"
    templates="$(cat "${log}.placed" | sed -E 's/.* template=([^ ]+) .*/\1/' | sort | tr '\n' ' ')"
    expected="$(printf '%s\n' "$(variant "${side}")" "${EVERY_SIDE}" "${LOCAL_AMERICA}" | sort | tr '\n' ' ')"
    check "AI ${side}: only its variant, the building for every side and the local American one (${templates})" \
        "$([[ "${templates}" == "${expected}" ]]; echo $?)"
    owners="$(cat "${log}.placed" | sed -E "s/.* template=([^ ]+) .* player_name='([^']*)'.*/\\1=\\2/" | sort | tr '\n' ' ')"
    aiOwner="$(grep -a -E "^TEST_MAP list_object .* template=${EVERY_SIDE} " "${log}.placed" | sed -E "s/.* player_name='([^']*)'.*/\\1/")"
    localOwner="$(grep -a -E "^TEST_MAP list_object .* template=${LOCAL_AMERICA} " "${log}.placed" | sed -E "s/.* player_name='([^']*)'.*/\\1/")"
    variantOwner="$(grep -a -E "^TEST_MAP list_object .* template=$(variant "${side}") " "${log}.placed" | sed -E "s/.* player_name='([^']*)'.*/\\1/")"
    check "AI ${side}: start position 2's buildings are the AI's, start 1's the local player's (${owners})" \
        "$([[ -n "${aiOwner}" && "${variantOwner}" == "${aiOwner}" && -n "${localOwner}" && "${localOwner}" != "${aiOwner}" ]]; echo $?)"
    check "AI ${side}: the map ran ${FRAMES} frames, 3 objects given (1 the local player's) and 3 left out" \
        "$(line "${log}" "^TEST_MAP ok frames=${FRAMES} mode=skirmish .* start_owned_local=1 start_owned=3 start_owned_skipped=3$")"
done

echo "-- ${fail} failed"
exit "${fail}"
