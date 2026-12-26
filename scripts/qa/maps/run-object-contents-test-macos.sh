#!/usr/bin/env bash
# Headless test (macOS): map objects with contents (objectContents). The objects a map object's objectContents lists
# ("AmericaInfantryRanger:2;AmericaInfantryMissileDefender:1") are created at the map load on the container's team and
# put inside it through its contain module; a list the container does not take whole is refused, the container stays
# empty and the map loads (GameLogic/ObjectContentsLoader.h).
#
# Usage:
#   ./scripts/qa/maps/run-object-contents-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# Driven the way an AI agent drives the editor: `end-editor-cli --serve` and curl, by text, nothing of the game's maps
# used (the map is generated; nothing from the game is written into the repository):
#   1. map.new "ObjectContents" (2 start positions); around start position 2 (the computer's), owned by it:
#      a Firebase with 2 Rangers and a Missile Defender, a Bunker with 3 Red Guards and 2 Tank Hunters, a Tunnel
#      Network with 5 Rebels (its player's network holds 10); and four lists that are refused: a Bunker with 6 Red
#      Guards (ContainMax 5), a Firebase with a Crusader (a garrison takes infantry only), a second Tunnel Network
#      with 6 Rebels (the network has room for 5 more) and a power plant with a Ranger (no contain module); next to
#      the Firebase and the Bunker a Crusader of start position 1 (the local player's) as their target;
#   2. the game (-headless -testMap, seed 1, the local player America at start 1, one AI America at start 2):
#      the Rangers, Missile Defender, Red Guards and Tank Hunters shoot from inside in the first frames; the Rebels
#      are in the tunnel network from the start (units in a tunnel cannot shoot: the Tunnel Network's contain module
#      does not let them); every created object is inside; nothing of a refused list is left; each refused list has
#      its line with the reason; the result line counts 13 objects put inside and 4 lists refused;
#   3. the same map saved and loaded at frame SAVE_FRAME (-testMapSaveFrame): at the next frame every object's CRC
#      and the logic CRC's parts (the objects, the random seed, the partition, the players) are those of the run
#      without the save (-testMapCrcLog), and at the end the objects are still inside. The whole logic CRC is not
#      compared: its computer player part (ai=) differs after the load already on the dev build before objectContents,
#      on this map with the contents ignored (and not without the computer player): a separate fix.
# Logs: logs/object-contents/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47816).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47816}"
FRAMES=90
# The first shot of each garrison at most this many frames after the start.
FIRST_SHOT_FRAMES=45
SAVE_FRAME=30
LOG_DIR="${PROJECT_ROOT}/logs/object-contents"
FIREBASE=AmericaFireBase
BUNKER=ChinaBunker
TUNNEL=GLATunnelNetwork
TARGET=AmericaTankCrusader
FIREBASE_CONTENTS="AmericaInfantryRanger:2;AmericaInfantryMissileDefender:1"
BUNKER_CONTENTS="ChinaInfantryRedguard:3;ChinaInfantryTankHunter:2"
TUNNEL_CONTENTS="GLAInfantryRebel:5"
CONTAINED="AmericaInfantryRanger;AmericaInfantryMissileDefender;ChinaInfantryRedguard;ChinaInfantryTankHunter;GLAInfantryRebel"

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
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}"/*.placed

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
for template in "${FIREBASE}" "${BUNKER}" "${TUNNEL}" "${TARGET}" AmericaPowerPlant ${CONTAINED//;/ }; do
    known="$(curl -s "${A}/templates?search=${template}" | json '"'"${template}"'" in [t["name"] for t in j["templates"]]')"
    check "the game has ${template}" "$([[ "${known}" == True ]]; echo $?)"
done
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
answer="$(send "$(printf 'map.new\tObjectContents\t160\t120\t30\t10\t%s\t2' "${texture}")")"
target="${USER_MAPS}/ObjectContents/ObjectContents.endmap"
check "map.new: ready, 2 start positions" \
    "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready && -f "${target}" ]]; echo $?)"
at="$(objects | json '" ".join(str(o[k]) for o in j["objects"] if o["start"] == 2 for k in ("x", "y"))')"
read -r startX startY <<<"${at}"
# place <template> <dx> <dy> <owner start> <objectContents or "">: placed at start position 2 + (dx, dy).
place() {
    local template="$1" dx="$2" dy="$3" start="$4" contents="$5" id
    send "$(printf 'map.place\t%s\t%s\t%s\t0\tteamStart%s' "${template}" \
        "$(python3 -c "print(${startX} + ${dx})")" "$(python3 -c "print(${startY} + ${dy})")" "${start}")" > /dev/null
    id="$(objects | json 'max(o["id"] for o in j["objects"] if o["template"] == "'"${template}"'")')"
    if [[ -n "${contents}" ]]; then
        send "$(printf 'selection.set\t%s' "${id}")" > /dev/null
        send "$(printf 'selection.property\tobjectContents\tstring\t%s' "${contents}")" > /dev/null
    fi
}
place "${FIREBASE}" 200 0 2 "${FIREBASE_CONTENTS}"
place "${TARGET}" 290 0 1 ""
place "${BUNKER}" -200 0 2 "${BUNKER_CONTENTS}"
place "${TARGET}" -290 0 1 ""
place "${TUNNEL}" 0 200 2 "${TUNNEL_CONTENTS}"
# The refused lists, away from the targets.
place "${BUNKER}" -200 -250 2 "ChinaInfantryRedguard:6"
place "${FIREBASE}" 200 -250 2 "${TARGET}:1"
place "${TUNNEL}" 0 -250 2 "GLAInfantryRebel:6"
place AmericaPowerPlant 0 -400 2 "AmericaInfantryRanger:1"
send "map.save_as	ObjectContents	replace" > /dev/null
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

line() { grep -a -E -q "$2" "$1"; echo $?; }
play() {  # log, extra arguments...
    local log="$1"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${target}" \
          -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 1 \
          -testMapAIFaction FactionAmerica -testMapAIStart 2 -testMapListObjects "${CONTAINED};${TARGET}" "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^TEST_MAP (start|ok|error|save_load|object_contents_refused|frame_crc)" "${log}" | sed "s/^/  game: /"
}
# contained <log> <template>: "<inside> <outside>" of that template's objects.
contained() {
    local inside outside
    inside="$(grep -a -c -E "^TEST_MAP list_object .* template=$2 .* contained=yes " "$1")"
    outside="$(grep -a -c -E "^TEST_MAP list_object .* template=$2 .* contained=no " "$1")"
    echo "${inside} ${outside}"
}
# firstShot <log> <template>: the frame of the first shot of that template, "none" without one.
firstShot() {
    local frame
    frame="$(grep -a -E "^TEST_MAP shot frame=[0-9]+ object=[0-9]+ template=$2 " "$1" | head -1 | sed -E 's/^TEST_MAP shot frame=([0-9]+) .*/\1/')"
    echo "${frame:-none}"
}
checkInside() {  # log, label
    for entry in AmericaInfantryRanger:2 AmericaInfantryMissileDefender:1 ChinaInfantryRedguard:3 ChinaInfantryTankHunter:2 GLAInfantryRebel:5; do
        local template="${entry%%:*}" count="${entry##*:}" counts
        counts="$(contained "$1" "${template}")"
        check "$2: ${count} ${template} inside and none outside (inside, outside: ${counts})" \
            "$([[ "${counts}" == "${count} 0" ]]; echo $?)"
    done
    local targets
    targets="$(contained "$1" "${TARGET}")"
    check "$2: the refused Crusader is gone, the 2 targets stand (inside, outside: ${targets})" \
        "$([[ "$(echo "${targets}" | cut -d' ' -f1)" == 0 && "$(echo "${targets}" | cut -d' ' -f2)" -le 2 ]]; echo $?)"
}

log="${LOG_DIR}/play.log"
play "${log}" -testMapShots "${CONTAINED}" -testMapCrcLog "$((SAVE_FRAME + 1))-$((SAVE_FRAME + 1))"
check "the map ran ${FRAMES} frames: 13 objects put inside, 4 lists refused" \
    "$(line "${log}" "^TEST_MAP ok frames=${FRAMES} mode=skirmish .* object_contents=13 object_contents_refused=4 ")"
for shooter in AmericaInfantryRanger AmericaInfantryMissileDefender ChinaInfantryRedguard ChinaInfantryTankHunter; do
    frame="$(firstShot "${log}" "${shooter}")"
    check "${shooter} shoots from inside by frame ${FIRST_SHOT_FRAMES} (first shot: ${frame})" \
        "$([[ "${frame}" != none && "${frame}" -le "${FIRST_SHOT_FRAMES}" ]]; echo $?)"
done
check "the Rebels in the tunnel network do not shoot (its contain module does not let them)" \
    "$([[ "$(firstShot "${log}" GLAInfantryRebel)" == none ]]; echo $?)"
checkInside "${log}" "play"
for reason in "template=${BUNKER} reason='no room for ChinaInfantryRedguard after 5 objects'" \
              "template=${FIREBASE} reason='it does not take ${TARGET}'" \
              "template=${TUNNEL} reason='no room for GLAInfantryRebel after 5 objects'" \
              "template=AmericaPowerPlant reason='the object has no contain module'"; do
    check "refused: ${reason}" "$(line "${log}" "^TEST_MAP object_contents_refused object=[0-9]+ ${reason}$")"
done

saved="${LOG_DIR}/save-load.log"
play "${saved}" -testMapSaveFrame "${SAVE_FRAME}" -testMapCrcLog "$((SAVE_FRAME + 1))-$((SAVE_FRAME + 1))"
check "save and load: saved and loaded at frame ${SAVE_FRAME}" \
    "$(line "${saved}" "^TEST_MAP save_load frame=${SAVE_FRAME} loaded_frame=${SAVE_FRAME} ")"
# crcParts <log>: the frame's CRC parts but the computer player's (ai=), then each object's CRC.
crcParts() {
    grep -a -E "^TEST_MAP frame_crc " "$1" | sed -E 's/.*( objects=[0-9A-F]+ seed=[0-9A-F]+ partition=[0-9A-F]+ players=[0-9A-F]+) ai=.*/\1/'
    grep -a -E "^TEST_MAP object_crc " "$1"
}
playParts="$(crcParts "${log}")"
savedParts="$(crcParts "${saved}")"
check "save and load: at frame $((SAVE_FRAME + 1)) every CRC part but ai= and each object's CRC are those without the save ($(echo "${savedParts}" | head -1))" \
    "$([[ -n "${playParts}" && "${playParts}" == "${savedParts}" ]]; echo $?)"
check "save and load: the map ran ${FRAMES} frames" "$(line "${saved}" "^TEST_MAP ok frames=${FRAMES} ")"
checkInside "${saved}" "after the load"

echo "-- ${fail} failed"
exit "${fail}"
