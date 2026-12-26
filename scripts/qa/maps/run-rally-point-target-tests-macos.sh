#!/usr/bin/env bash
# Headless tests (macOS): a factory's rally point on a building (GameLogic/RallyPointTargetRule.h). The Set Rally
# Point button's click on a building (-testMapRallyPoint name,target,frame sends what the click sends: MSG_SET_RALLY_POINT
# with the building's ID) puts the rally point on it; each unit the factory makes then goes into it while it has room
# after the units already on their way in, stands next to it when it has none, attacks it when it is an enemy's, and goes
# to where it was when it is gone.
#
# Usage:
#   ./scripts/qa/maps/run-rally-point-target-tests-macos.sh [GeneralsXZH.app]
#
# The map: Tournament Desert (MapsZH.big) with the buildings of rally-point-target/objects.json (nothing of the game is
# written into the repository). The local player America, one computer player (America), seed 1:
#   bunker:   the American Barracks' rally point on the Bunker (holds 5), 6 Missile Defenders: 5 inside, the 6th next to
#             it; saved and loaded on the way (save-load) with the same end and the same CRCs after the load; the run's
#             replay played back without a CRC mismatch (replay);
#   queue:    the China Barracks (QueueProductionExitUpdate) the same way, 3 Tank Hunters: all 3 inside;
#   tunnel:   the GLA Barracks' rally point on TunnelNorth; TunnelSouth already holds 8 Rebels and Walker is on its way into
#             it (the network holds 10 for all tunnels): of the 2 Rebels made, the 1st goes in, the 2nd stands next to
#             TunnelNorth, and Walker still finds room (10 inside);
#   enemy:    the American Barracks' rally point on the computer's Power Plant, 2 Missile Defenders: they attack it;
#   gone:     the same, the Power Plant killed before the first one comes out: it goes to where the plant stood.
# Logs: logs/rally-point-target/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=2700
SAVE_FRAME=700
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/rally-point-target"
LOG_DIR="${PROJECT_ROOT}/logs/rally-point-target"
MAP=RallyPointTargetTest
DEFENDER=AmericaInfantryMissileDefender
DEFENDER_BUTTON=Command_ConstructAmericaInfantryMissileDefender
# Where the buildings stand (objects.json).
BUNKER_AT="900 800"
TUNNEL_NORTH_AT="1380 750"
PLANT_AT="700 980"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_DATA="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH"
mkdir -p "${USER_DATA}/Maps/${MAP}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}"/*.rep

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${USER_DATA}/Maps/${MAP}/${MAP}.map" "${TEST_DIR}/objects.json" || exit 100

game() {  # log name, game arguments
    local log="${LOG_DIR}/$1.log"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" GENERALSX_USER_DATA_DIR="${USER_DATA}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}
play() {  # log name, frames, game arguments
    local name="$1" frames="$2"
    shift 2
    rm -f "${USER_DATA}/Replays/"*.rep
    game "${name}" -testMap "${MAP}" -testMapFrames "${frames}" -testMapSeed 1 -testMapAI 1 -testMapAIFaction FactionAmerica "$@"
}
builds() {  # producer, button, count: the -testMapBuild list
    local list="" i
    for ((i = 0; i < $3; i++)); do list="${list:+${list};}$1,$2,40"; done
    echo "${list}"
}

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
line() {  # log, extended regex: 0 when a line matches
    grep -a -q -E "$2" "$1"; echo $?
}
# counts <log> <template>: "<inside> <outside>" of the listed objects of the template.
counts() {
    local lines
    lines="$(grep -a -E "^TEST_MAP list_object .* template=$2 " "$1")"
    echo "$(grep -c "contained=yes" <<<"${lines}") $(grep -c "contained=no" <<<"${lines}")"
}
# outsideNear <log> <template> <x y> <distance>: 0 when every listed object of the template that is not inside stands
# within the distance of x,y (and there is one).
outsideNear() {
    grep -a -E "^TEST_MAP list_object .* template=$2 .* contained=no" "$1" | tr ' ' '\n' | grep -E "^[xy]=" | paste - - \
        | sed -E 's/x=([-0-9.]+)\ty=([-0-9.]+)/\1 \2/' \
        | awk -v at="$3" -v limit="$4" 'BEGIN { split(at, p, " ") } { n++; d = sqrt(($1 - p[1])^2 + ($2 - p[2])^2); if (d > limit) bad++ }
                                       END { exit (n > 0 && bad == 0) ? 0 : 1 }'
    echo $?
}
health() {  # log, object name: "<health> <max_health>"
    grep -a -m1 -E "^TEST_MAP list_object .* name='$2' " "$1" | tr ' ' '\n' | sed -n -E 's/^(max_)?health=//p' | paste -sd' ' -
}

DEFENDERS6="$(builds Barracks "${DEFENDER_BUTTON}" 6)"
bunkerRun() {  # log name, extra arguments
    play "$1" "${FRAMES}" -testMapRallyPoint "Barracks,Bunker,30" -testMapBuild "${DEFENDERS6}" \
        -testMapListObjects "${DEFENDER};ChinaBunker" -testMapCrcLog "$((SAVE_FRAME + 1))-$((SAVE_FRAME + 1))" "${@:2}"
}
checkBunker() {  # log name
    local log="${LOG_DIR}/$1.log" c
    c="$(counts "${log}" "${DEFENDER}")"
    check "$1: the map ran ${FRAMES} frames" "$(line "${log}" "^TEST_MAP ok frames=${FRAMES} ")"
    check "$1: the rally point is on the Bunker" \
        "$(line "${log}" "^TEST_MAP rally_point object=Barracks set=yes x=900.0 y=800.0 target=Bunker on_target=yes$")"
    check "$1: 5 Missile Defenders in the Bunker, 1 outside (inside, outside: ${c})" "$([[ "${c}" == "5 1" ]]; echo $?)"
    check "$1: the 6th stands next to the Bunker" "$(outsideNear "${log}" "${DEFENDER}" "${BUNKER_AT}" 120)"
}

bunkerRun bunker
cp "${USER_DATA}/Replays/"*.rep "${LOG_DIR}/bunker.rep" 2>/dev/null
checkBunker bunker

bunkerRun save-load -testMapSaveFrame "${SAVE_FRAME}"
check "save-load: saved and loaded at frame ${SAVE_FRAME}" \
    "$(line "${LOG_DIR}/save-load.log" "^TEST_MAP save_load frame=${SAVE_FRAME} loaded_frame=${SAVE_FRAME} ")"
checkBunker save-load
# crcParts <log>: the frame's CRC parts but the computer player's (ai=, it differs after a load already without this
# feature: run-object-contents-test-macos.sh), then each object's CRC.
crcParts() {
    grep -a -E "^TEST_MAP frame_crc " "$1" | sed -E 's/.*( objects=[0-9A-F]+ seed=[0-9A-F]+ partition=[0-9A-F]+ players=[0-9A-F]+) ai=.*/\1/'
    grep -a -E "^TEST_MAP object_crc " "$1"
}
playParts="$(crcParts "${LOG_DIR}/bunker.log")"
savedParts="$(crcParts "${LOG_DIR}/save-load.log")"
check "save-load: at frame $((SAVE_FRAME + 1)) the CRC parts and each object's CRC are those without the save" \
    "$([[ -n "${playParts}" && "${playParts}" == "${savedParts}" ]]; echo $?)"

if [[ -f "${LOG_DIR}/bunker.rep" ]]; then
    game replay -replay "${LOG_DIR}/bunker.rep"
    compares="$(grep -a -c "REPLAY_CRC_COMPARE" "${LOG_DIR}/replay.log")"
    mismatches="$(grep -a -c "REPLAY_CRC_COMPARE.* MISMATCH" "${LOG_DIR}/replay.log")"
    check "replay: the bunker run's replay plays back with its CRCs (compared ${compares}, mismatched ${mismatches})" \
        "$([[ "${compares}" -gt 0 && "${mismatches}" == 0 ]]; echo $?)"
else
    check "replay: the bunker run recorded a replay" 1
fi

play queue "${FRAMES}" -testMapRallyPoint "ChinaBarracks,Bunker,30" \
    -testMapBuild "$(builds ChinaBarracks Command_ConstructChinaInfantryTankHunter 3)" -testMapListObjects ChinaInfantryTankHunter
c="$(counts "${LOG_DIR}/queue.log" ChinaInfantryTankHunter)"
check "queue: the rally point is on the Bunker" \
    "$(line "${LOG_DIR}/queue.log" "^TEST_MAP rally_point object=ChinaBarracks set=yes .* target=Bunker on_target=yes$")"
check "queue: 3 Tank Hunters in the Bunker (inside, outside: ${c})" "$([[ "${c}" == "3 0" ]]; echo $?)"

play tunnel "${FRAMES}" -testMapRallyPoint "GlaBarracks,TunnelNorth,30" \
    -testMapBuild "$(builds GlaBarracks Command_ConstructGLAInfantryRebel 2)" -testMapListObjects GLAInfantryRebel
log="${LOG_DIR}/tunnel.log"
c="$(counts "${log}" GLAInfantryRebel)"
check "tunnel: the rally point is on TunnelNorth" \
    "$(line "${log}" "^TEST_MAP rally_point object=GlaBarracks set=yes .* target=TunnelNorth on_target=yes$")"
check "tunnel: 10 Rebels in the network, 1 outside (inside, outside: ${c})" "$([[ "${c}" == "10 1" ]]; echo $?)"
check "tunnel: Walker, on its way into TunnelSouth, got in" \
    "$(line "${log}" "^TEST_MAP list_object .* template=GLAInfantryRebel name='Walker' .* contained=yes")"
check "tunnel: the 2nd Rebel made stands next to TunnelNorth" "$(outsideNear "${log}" GLAInfantryRebel "${TUNNEL_NORTH_AT}" 150)"

play enemy 1500 -testMapRallyPoint "Barracks,EnemyPlant,30" -testMapBuild "$(builds Barracks "${DEFENDER_BUTTON}" 2)" \
    -testMapListObjects "${DEFENDER};ChinaPowerPlant"
log="${LOG_DIR}/enemy.log"
h="$(health "${log}" EnemyPlant)"
check "enemy: the rally point is on the computer's Power Plant" \
    "$(line "${log}" "^TEST_MAP rally_point object=Barracks set=yes .* target=EnemyPlant on_target=yes$")"
check "enemy: the Missile Defenders attack it (health, max: ${h:-none})" \
    "$(awk -v h="${h}" 'BEGIN { split(h, p, " "); exit (p[2] != "" && p[1] < p[2]) ? 0 : 1 }'; echo $?)"

play gone 900 -testMapRallyPoint "Barracks,EnemyPlant,30" -testMapBuild "$(builds Barracks "${DEFENDER_BUTTON}" 1)" \
    -testMapKill "EnemyPlant,NORMAL,100" -testMapListObjects "${DEFENDER}"
log="${LOG_DIR}/gone.log"
check "gone: the Power Plant was killed at frame 100" "$(line "${log}" "^TEST_MAP kill frame=100 name=EnemyPlant ")"
check "gone: the Missile Defender went to where it stood" "$(outsideNear "${log}" "${DEFENDER}" "${PLANT_AT}" 60)"

echo "rally point target tests: ${fail} failed"
exit "${fail}"
