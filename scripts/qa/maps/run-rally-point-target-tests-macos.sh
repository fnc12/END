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
# The second map: Tournament Desert with the buildings of rally-point-target/buildings.json, the same players:
#   palace:           the GLA Barracks' rally point on the GLA Palace (holds 5), 6 Rebels: 5 inside, the 6th next to it;
#   fire-base:        the American Barracks' rally point on the Firebase (holds 4), 5 Missile Defenders: 4 inside, the
#                     5th next to it;
#   fire-base-humvee: the War Factory's rally point on the Firebase (infantry only): the Humvee stands still next to it;
#   civilian:         the GLA Barracks' rally point on an empty civilian building (the neutral player's), 3 Rebels: all
#                     3 inside, the building becomes the local player's;
#   taken-ground:     a civilian building garrisoned by 2 Rangers of the computer (so the computer's), the American
#                     Barracks' rally point on the ground next to it: the Missile Defenders walk up to it;
#   taken:            the same with the rally point on the building: an enemy's building, so they attack it from their
#                     weapons' range, none goes in.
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
BUILDINGS_MAP=RallyPointBuildingsTest
DEFENDER=AmericaInfantryMissileDefender
DEFENDER_BUTTON=Command_ConstructAmericaInfantryMissileDefender
# Where the buildings stand (objects.json).
BUNKER_AT="900 800"
TUNNEL_NORTH_AT="1380 750"
PLANT_AT="700 980"
# Where the buildings of the second map stand (buildings.json).
PALACE_AT="900 800"
FIRE_BASE_AT="900 1100"
CIVILIAN_TAKEN_AT="1300 1200"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_DATA="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH"
mkdir -p "${USER_DATA}/Maps/${MAP}" "${USER_DATA}/Maps/${BUILDINGS_MAP}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}"/*.rep

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${USER_DATA}/Maps/${MAP}/${MAP}.map" "${TEST_DIR}/objects.json" || exit 100
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${USER_DATA}/Maps/${BUILDINGS_MAP}/${BUILDINGS_MAP}.map" \
    "${TEST_DIR}/buildings.json" || exit 100

game() {  # log name, game arguments
    local log="${LOG_DIR}/$1.log"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" GENERALSX_USER_DATA_DIR="${USER_DATA}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}
playMap() {  # map, log name, frames, game arguments
    local map="$1" name="$2" frames="$3"
    shift 3
    rm -f "${USER_DATA}/Replays/"*.rep
    game "${name}" -testMap "${map}" -testMapFrames "${frames}" -testMapSeed 1 -testMapAI 1 -testMapAIFaction FactionAmerica "$@"
}
play() {  # log name, frames, game arguments: on the first map
    playMap "${MAP}" "$@"
}
playBuildings() {  # log name, frames, game arguments: on the second map (buildings.json)
    playMap "${BUILDINGS_MAP}" "$@"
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
# outsideBetween <log> <template> <x y> <min> <max>: 0 when every listed object of the template that is not inside
# stands between min and max from x,y (and there is one).
outsideBetween() {
    grep -a -E "^TEST_MAP list_object .* template=$2 .* contained=no" "$1" | tr ' ' '\n' | grep -E "^[xy]=" | paste - - \
        | sed -E 's/x=([-0-9.]+)\ty=([-0-9.]+)/\1 \2/' \
        | awk -v at="$3" -v low="$4" -v high="$5" 'BEGIN { split(at, p, " ") }
              { n++; d = sqrt(($1 - p[1])^2 + ($2 - p[2])^2); if (d < low || d > high) bad++ }
              END { exit (n > 0 && bad == 0) ? 0 : 1 }'
    echo $?
}
# outsideNear <log> <template> <x y> <distance>: 0 when every listed object of the template that is not inside stands
# within the distance of x,y (and there is one).
outsideNear() {
    outsideBetween "$1" "$2" "$3" 0 "$4"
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
cp "${USER_DATA}/Replays/00000000.rep" "${LOG_DIR}/bunker.rep" 2>/dev/null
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

# The second map (buildings.json): more kinds of buildings.
# player <log> <object name>: the player_name= of the object's line.
player() {
    grep -a -m1 -E "^TEST_MAP list_object .* name='$2' " "$1" | sed -n -E "s/.* player_name='([^']*)'.*/\1/p"
}
REBEL=GLAInfantryRebel
REBEL_BUTTON=Command_ConstructGLAInfantryRebel
RANGER=AmericaInfantryRanger

playBuildings palace "${FRAMES}" -testMapRallyPoint "GlaBarracks,Palace,30" -testMapBuild "$(builds GlaBarracks "${REBEL_BUTTON}" 6)" \
    -testMapListObjects "${REBEL}"
log="${LOG_DIR}/palace.log"
c="$(counts "${log}" "${REBEL}")"
check "palace: the rally point is on the Palace" \
    "$(line "${log}" "^TEST_MAP rally_point object=GlaBarracks set=yes x=900.0 y=800.0 target=Palace on_target=yes$")"
check "palace: 5 Rebels in the Palace, 1 outside (inside, outside: ${c})" "$([[ "${c}" == "5 1" ]]; echo $?)"
check "palace: the 6th stands next to the Palace" "$(outsideNear "${log}" "${REBEL}" "${PALACE_AT}" 120)"

playBuildings fire-base "${FRAMES}" -testMapRallyPoint "Barracks,FireBase,30" -testMapBuild "$(builds Barracks "${DEFENDER_BUTTON}" 5)" \
    -testMapListObjects "${DEFENDER}"
log="${LOG_DIR}/fire-base.log"
c="$(counts "${log}" "${DEFENDER}")"
check "fire-base: the rally point is on the Firebase" \
    "$(line "${log}" "^TEST_MAP rally_point object=Barracks set=yes x=900.0 y=1100.0 target=FireBase on_target=yes$")"
check "fire-base: 4 Missile Defenders in the Firebase, 1 outside (inside, outside: ${c})" "$([[ "${c}" == "4 1" ]]; echo $?)"
check "fire-base: the 5th stands next to the Firebase" "$(outsideNear "${log}" "${DEFENDER}" "${FIRE_BASE_AT}" 120)"

# The Firebase takes infantry only (GarrisonContain: AllowInsideKindOf INFANTRY; no infantry of the American Barracks is
# NO_GARRISON, only the Pilot is): a Humvee stands next to it, still, instead of trying to get in.
playBuildings fire-base-humvee 1500 -testMapRallyPoint "WarFactory,FireBase,30" \
    -testMapBuild "$(builds WarFactory Command_ConstructAmericaVehicleHumvee 1)" -testMapListObjects AmericaVehicleHumvee
log="${LOG_DIR}/fire-base-humvee.log"
c="$(counts "${log}" AmericaVehicleHumvee)"
check "fire-base-humvee: the rally point is on the Firebase" \
    "$(line "${log}" "^TEST_MAP rally_point object=WarFactory set=yes .* target=FireBase on_target=yes$")"
check "fire-base-humvee: the Humvee is not inside (inside, outside: ${c})" "$([[ "${c}" == "0 1" ]]; echo $?)"
check "fire-base-humvee: it stands next to the Firebase" "$(outsideNear "${log}" AmericaVehicleHumvee "${FIRE_BASE_AT}" 120)"
check "fire-base-humvee: it stands still" \
    "$(line "${log}" "^TEST_MAP list_object .* template=AmericaVehicleHumvee .* velocity=0,0,0 ")"

playBuildings civilian "${FRAMES}" -testMapRallyPoint "GlaBarracks,CivilianEmpty,30" \
    -testMapBuild "$(builds GlaBarracks "${REBEL_BUTTON}" 3)" -testMapListObjects "${REBEL};StanApartment02"
log="${LOG_DIR}/civilian.log"
c="$(counts "${log}" "${REBEL}")"
check "civilian: the rally point is on the empty neutral building" \
    "$(line "${log}" "^TEST_MAP rally_point object=GlaBarracks set=yes .* target=CivilianEmpty on_target=yes$")"
check "civilian: 3 Rebels in it (inside, outside: ${c})" "$([[ "${c}" == "3 0" ]]; echo $?)"
check "civilian: the building is now the local player's (owner: $(player "${log}" CivilianEmpty))" \
    "$([[ "$(player "${log}" CivilianEmpty)" == player0 ]]; echo $?)"

# A neutral building garrisoned by the computer's Rangers is the computer's (GarrisonContain takes its garrison's team):
# an enemy's building, so the Missile Defenders attack it. Told to stand next to it (the rally point on the ground there:
# taken-ground) they walk up to it; told to attack it they stop at their weapons' range.
TAKEN_LIST="${DEFENDER};StanApartment02;${RANGER}"
playBuildings taken-ground 1500 -testMapRallyPoint "Barracks,1230,1200,30" -testMapBuild "$(builds Barracks "${DEFENDER_BUTTON}" 2)" \
    -testMapListObjects "${TAKEN_LIST}"
log="${LOG_DIR}/taken-ground.log"
check "taken-ground: the building is the computer's, its Rangers inside (owner: $(player "${log}" CivilianTaken))" \
    "$([[ "$(player "${log}" CivilianTaken)" == player1 && \
         "$(grep -a -c -E "^TEST_MAP list_object .* name='EnemyRanger[12]' .* contained=yes" "${log}")" == 2 ]]; echo $?)"
check "taken-ground: with the rally point on the ground the Missile Defenders walk up to it" \
    "$(outsideNear "${log}" "${DEFENDER}" "${CIVILIAN_TAKEN_AT}" 100)"
playBuildings taken 1500 -testMapRallyPoint "Barracks,CivilianTaken,30" -testMapBuild "$(builds Barracks "${DEFENDER_BUTTON}" 2)" \
    -testMapListObjects "${TAKEN_LIST}"
log="${LOG_DIR}/taken.log"
c="$(counts "${log}" "${DEFENDER}")"
h="$(health "${log}" CivilianTaken)"
check "taken: the rally point is on the garrisoned building" \
    "$(line "${log}" "^TEST_MAP rally_point object=Barracks set=yes .* target=CivilianTaken on_target=yes$")"
check "taken: no Missile Defender went in (inside, outside: ${c})" "$([[ "${c}" == "0 2" ]]; echo $?)"
check "taken: they attack it from their weapons' range" "$(outsideBetween "${log}" "${DEFENDER}" "${CIVILIAN_TAKEN_AT}" 150 260)"
check "taken: the building is damaged (health, max: ${h:-none})" \
    "$(awk -v h="${h}" 'BEGIN { split(h, p, " "); exit (p[2] != "" && p[1] < p[2]) ? 0 : 1 }'; echo $?)"

echo "rally point target tests: ${fail} failed"
exit "${fail}"
