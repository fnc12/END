#!/usr/bin/env bash
# Headless test (macOS): the attack-move orders of the END triggers (END-CORRIDORS C11), object.attack_move_path and
# object.attack_move_to: units made by the map's triggers go where they are sent and fight the enemies they meet on the
# way, then go on (object.did_finish_fight when a fight is over, with object.current_waypoint and object.facing_angle);
# a save and a load on the way change nothing.
#
# Usage:
#   ./scripts/qa/maps/run-attack-move-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
#   1. A generated map (end-editor-cli, by text) with waypoints next to start position 1: the linked path PathStart ->
#      PathBend -> PathEnd (a bent corridor: east, then north), the spots where the triggers make the units, and the
#      trigger set attack-move/attack-move.etg. At the start it makes three Rangers of player(1) (the squad) and orders
#      each to object.attack_move_path from PathStart, with an enemy Ranger of player(2) (the computer) standing on the
#      first leg; a Crusader of player(1) told to object.attack_move_to TankGoal with an enemy Humvee on its line; a
#      Ranger told to attack-move to object.position of a Humvee of its own; and orders that do nothing (no object, no
#      position; orders to a dying enemy).
#   2. The game: the squad hits and kills the enemy on the path, passes PathBend after that and stands at PathEnd; the
#      Crusader hits and kills the Humvee and stands at TankGoal; the Ranger stands by the Humvee; the Ranger with no
#      position stands where it was made (within a few units: the pathfinder may centre it on its cell).
#      A save during a fight is not checked here: an idle Crusader fighting a Humvee goes on differently after a load
#      (its health and ammunition lag a frame), without any order of the triggers; to be fixed on its own.
#   3. The same game with a save and a load at each frame of SAVE_FRAMES (450: the squad after its fight on the first
#      leg, before PathBend; 700: the squad on the second leg): the load gives the saved CRC, every later frame's logic CRC with all its parts and every
#      object's CRC are those without the load, every unit ends at the exact position it reaches without it, and the
#      trigger variables are the same.
# Logs: logs/attack-move/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600), AGENT_PORT (default 47819).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
PORT="${AGENT_PORT:-47819}"
LOG_DIR="${PROJECT_ROOT}/logs/attack-move"
TRIGGERS="${PROJECT_ROOT}/scripts/qa/maps/attack-move/attack-move.etg"
MAP=AttackMoveTest
FRAMES=1800
SAVE_FRAMES=(450 700)

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

WORK="$(mktemp -d)"
SERVER=""
cleanup() {
    [[ -n "${SERVER}" ]] && kill "${SERVER}" 2>/dev/null
    rm -rf "${WORK}"
}
trap cleanup EXIT
mkdir -p "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then
        echo "PASS  $1"
    else
        echo "FAIL  $1"
        fail=$((fail + 1))
    fi
}
line() { grep -a -E -q "$2" "$1"; echo $?; }
variable() {  # log, name: the trigger variable's value at the end
    grep -a -E "^TEST_MAP trigger_variable name=$2 value=" "$1" | tail -1 | sed -E 's/.* value=//'
}

# 1. The generated map, into a folder every run's user maps get.
MAPS="${WORK}/maps"
mkdir -p "${MAPS}"
"${CLI}" "${ZH_DATA}" --base "${GEN_DATA}" --db "${WORK}/store.sqlite" --serve "${PORT}" > "${LOG_DIR}/editor.log" 2>&1 &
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
send "$(printf 'maps.user\t%s' "${MAPS}")" > /dev/null
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
send "$(printf 'map.new\t%s\t200\t200\t30\t10\t%s\t2' "${MAP}" "${texture}")" > /dev/null
read -r startX startY <<<"$(curl -s "${A}/map/objects" | json '" ".join(str(o[k]) for o in j["objects"] if o["start"] == 1 for k in ("x", "y"))')"
echo "start position 1 at ${startX} ${startY}"
# waypoint <name> <dx> <dy>: a waypoint at start position 1 + (dx, dy), linked from the selected waypoint if any.
waypoint() {
    send "$(printf 'map.click_right\t%s\t%s\t' "$(python3 -c "print(${startX} + $2)")" "$(python3 -c "print(${startY} + $3)")")" > /dev/null
    send "$(printf 'selection.property\twaypointName\tstring\t%s' "$1")" > /dev/null
}
send "placement.waypoint" > /dev/null
send "$(printf 'selection.set\t')" > /dev/null
# The bent path: PathStart -> PathBend -> PathEnd, each linked from the one before.
waypoint PathStart 150 300
waypoint PathBend 500 300
waypoint PathEnd 500 650
send "$(printf 'selection.set\t')" > /dev/null
# alone <name> <dx> <dy>: a waypoint linked to none.
alone() {
    waypoint "$@"
    send "$(printf 'selection.set\t')" > /dev/null
}
alone SquadSpot1 100 280
alone SquadSpot2 100 300
alone SquadSpot3 100 320
alone PathEnemySpot 330 300
alone TankSpot 150 -250
alone LineEnemySpot 350 -250
alone TankGoal 550 -250
alone FollowerSpot 150 -400
alone MarkerSpot 450 -400
alone IdleSpot 150 -100
send "placement.cancel" > /dev/null
triggersText="$(python3 -I -c 'import sys; t = open(sys.argv[1], encoding="utf-8").read(); print(t.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n"), end="")' "${TRIGGERS}")"
answer="$(send "$(printf 'triggers.set_all_text\t%s' "${triggersText}")")"
check "the trigger set is accepted (${answer:0:120})" "$([[ "${answer}" != *error* ]]; echo $?)"
send "map.save_as	${MAP}	replace" > /dev/null
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""
check "the generated map is saved" "$([[ -f "${MAPS}/${MAP}/${MAP}.endmap" ]]; echo $?)"

UNITS='AmericaTankCrusader;AmericaInfantryRanger;AmericaVehicleHumvee'
gameArguments=(-testMapFrames "${FRAMES}" -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 1
    -testMapAIFaction FactionAmerica -testMapAIStart 2 -testMapListObjects "${UNITS}" -testMapCrcLog "1-${FRAMES}")

play() {  # log name, more game arguments
    local name="$1"
    shift
    local home="${WORK}/home-${name}"
    mkdir -p "${home}/user/Maps" "${home}/user/Save"
    cp -R "${MAPS}/." "${home}/user/Maps/"
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${home}" GENERALSX_USER_DATA_DIR="${home}/user" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "${home}/user/Maps/${MAP}/${MAP}.endmap" -testMapSeed 1 "${gameArguments[@]}" "$@" ) \
        > "${LOG_DIR}/${name}.log" 2>&1
    echo "exit $?" >> "${LOG_DIR}/${name}.log"
    grep -a -E "^(TEST_MAP (save_load|ok|error|end_triggers |trigger_variable )|TRIGGER_ERROR)" "${LOG_DIR}/${name}.log" |
        sed "s/^/  ${name}: /"
}
# crcLines <log> <frame>: after that frame, every frame's logic CRC with its parts and every object's CRC.
crcLines() {
    grep -a -E "^TEST_MAP (frame_crc|object_crc) " "${LOG_DIR}/$1.log" |
        awk -v after="$2" '{ split($3, frame, "="); if (frame[2] + 0 > after) print }'
}
# positions <log>: each unit's CRC, exact position and angle, and velocity after the last frame.
positions() {
    grep -a -E "^TEST_MAP list_object " "${LOG_DIR}/$1.log" |
        sed -E 's/^TEST_MAP list_object (id=[0-9]+) .* (crc=[0-9A-F]+ exact=[^ ]+ velocity=[^ ]+) .*/\1 \2/'
}
variables() {
    grep -a -E "^TEST_MAP trigger_variable " "${LOG_DIR}/$1.log"
}

# 2. The game.
play Plain
log="${LOG_DIR}/Plain.log"
check "the map ran ${FRAMES} frames" "$(line "${log}" "^TEST_MAP ok frames=${FRAMES} ")"
check "six triggers, every function implemented" \
    "$(line "${log}" "^TEST_MAP end_triggers active=yes triggers=6 .* missing_functions=-$")"
check "no trigger failed" "$([[ -z "$(grep -a -E '^(TRIGGER_ERROR|TEST_MAP trigger name=.* failed=1)' "${log}")" ]]; echo $?)"
hits="$(variable "${log}" PathEnemyHitBySquad)"
died="$(variable "${log}" PathEnemyDiedAt)"
bend="$(variable "${log}" SquadPassedBendAt)"
check "attack_move_path: the squad fought the enemy on the path (${hits:-no} hits)" "$([[ "${hits:-0}" -gt 0 ]]; echo $?)"
check "attack_move_path: the enemy on the path died" "$([[ "$(variable "${log}" PathEnemyDied)" == 1 ]]; echo $?)"
check "attack_move_path: the squad went on after the fight, past PathBend (enemy dead at ${died:-?} s, bend at ${bend:-?} s)" \
    "$([[ "$(variable "${log}" SquadPassedBend)" == 1 && "${died:-99}" -le "${bend:-0}" ]]; echo $?)"
alive="$(variable "${log}" SquadAlive)"
check "attack_move_path: every living Ranger of the squad (${alive:-0}) stands at PathEnd, the end of the path" \
    "$([[ "${alive:-0}" -gt 0 && "$(variable "${log}" SquadAtEnd)" == "${alive}" ]]; echo $?)"
check "attack_move_to: the Crusader fought the Humvee on its line ($(variable "${log}" LineEnemyHitByTank) hits)" \
    "$([[ "$(variable "${log}" LineEnemyHitByTank)" -gt 0 ]]; echo $?)"
check "attack_move_to: the Humvee died" "$([[ "$(variable "${log}" LineEnemyDied)" == 1 ]]; echo $?)"
check "attack_move_to: the Crusader stands at TankGoal" "$([[ "$(variable "${log}" TankAtGoal)" == 1 ]]; echo $?)"
check "attack_move_to the position of another object: the Ranger stands by that Humvee" \
    "$([[ "$(variable "${log}" FollowerAtMarker)" == 1 ]]; echo $?)"
check "attack_move_to no position does nothing: the Ranger stands where it was made" \
    "$([[ "$(variable "${log}" IdleStayed)" == 1 ]]; echo $?)"
squadFinished="$(variable "${log}" SquadFightsFinished)"
check "object.did_finish_fight: the squad's fight on the path is over and it goes on (${squadFinished:-no} events, $(variable "${log}" SquadFinishedTowardsBend) of them walking to PathBend: object.current_waypoint)" \
    "$([[ "${squadFinished:-0}" -gt 0 && "$(variable "${log}" SquadFinishedTowardsBend)" == "${squadFinished}" ]]; echo $?)"
check "object.current_waypoint: on the path's last leg the squad walks to PathEnd, at its end it follows no path" \
    "$([[ "$(variable "${log}" SquadHeadedToEnd)" == 1 && "$(variable "${log}" SquadOnPathAtEnd)" == 0 ]]; echo $?)"
facing="$(variable "${log}" TankFacingDegrees)"
check "object.did_finish_fight: the Crusader's fight is over ($(variable "${log}" TankFightsFinished) events), its attack-move to a point has no waypoint, it faces east to the Humvee (math.rad_to_deg(object.facing_angle): cell ${facing:-none})" \
    "$([[ "$(variable "${log}" TankFightsFinished)" -gt 0 && "$(variable "${log}" TankFinishedOffPath)" == 1 && \
        "${facing:-x}" =~ ^-?[0-9]+$ && "${facing#-}" -le $((30 * 65536)) ]]; echo $?)"
legFacing="$(variable "${log}" SquadLegFacingDegrees)"
check "object.facing_angle: on the last leg (PathBend -> PathEnd, north) the Ranger faces north, 90 degrees (math.rad_to_deg: cell ${legFacing:-none})" \
    "$([[ "${legFacing:-x}" =~ ^-?[0-9]+$ && "${legFacing}" -ge $((60 * 65536)) && "${legFacing}" -le $((120 * 65536)) ]]; echo $?)"
check "math.deg_to_rad(180) is pi (cell $(variable "${log}" HalfTurn)), math.rad_to_deg(1.5708) is 90.0003 (cell $(variable "${log}" QuarterTurnDegrees))" \
    "$([[ "$(variable "${log}" HalfTurn)" == 205887 && "$(variable "${log}" QuarterTurnDegrees)" == 5898257 ]]; echo $?)"

# 3. With a save and a load on the way.
for frame in "${SAVE_FRAMES[@]}"; do
    name="Saved${frame}"
    play "${name}" -testMapSaveFrame "${frame}"
    check "save at ${frame}: the load gives the saved CRC" \
        "$(line "${LOG_DIR}/${name}.log" "^TEST_MAP save_load frame=${frame} loaded_frame=${frame} crc_before=([0-9A-F]{8}) crc_after=\1 ")"
    first="$(diff <(crcLines Plain "${frame}") <(crcLines "${name}" "${frame}") | grep -a -m1 -E '^[<>]' | cut -c1-160)"
    check "save at ${frame}: every later frame's CRC (all parts) and every object's CRC are those without the load${first:+ (first difference: ${first})}" \
        "$([[ -n "$(crcLines Plain "${frame}")" && -z "${first}" ]]; echo $?)"
    check "save at ${frame}: every unit ends at the exact position it reaches without the load" \
        "$([[ -n "$(positions Plain)" && "$(positions Plain)" == "$(positions "${name}")" ]]; echo $?)"
    check "save at ${frame}: the trigger variables are those without the load" \
        "$([[ -n "$(variables Plain)" && "$(variables Plain)" == "$(variables "${name}")" ]]; echo $?)"
done

echo "-- ${fail} failed"
exit "${fail}"
