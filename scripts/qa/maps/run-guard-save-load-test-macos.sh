#!/usr/bin/env bash
# Headless test (macOS): units in the guard machines (a guard order, a unit that retaliates) go on after a save and a
# load exactly as without them.
#
# Usage:
#   ./scripts/qa/maps/run-guard-save-load-test-macos.sh [GeneralsXZH.app] [end-editor-cli] [old END.app]
#
# The guard machines' states run an attack inside them (AIAttackState with its exit conditions) and saved none of it:
# on a load the inner and attack-aggressor states entered again (a new attack, a new give up frame, a new attack path
# request that came 2 seconds late), and the outer states lost their attack. A guarding or retaliating unit attacked
# about 60 frames later than in the saved game. The guard mode was not saved either, and a load of a frame with a path
# search gave another logic CRC (Pathfinder::cumulativeCellsAllocated, the cells the frame's searches examined).
#
#   1. A generated map (end-editor-cli, by text) of 200 by 200 cells, next to start position 1: a Humvee (Scout), a
#      Crusader (Guard) behind it, and an enemy Humvee (Line, of start position 2) to the east. At frame 10 Scout is
#      ordered to force-attack the ground far past Line (-testMapAttackGround): it drives up to Line and they shoot.
#   2. Retaliate: Guard has no order, joins the fight when Line shoots Scout (AIGuardRetaliate) and kills Line. The game
#      without a save, then with a save and a load at each frame of RETALIATE_SAVE_FRAMES (Guard on its way to Line).
#   3. Guard: at frame 5 Guard is ordered to guard its position (-testMapGuard, AIGuard), goes for Line and kills it,
#      then comes back. Saves at each frame of GUARD_SAVE_FRAMES: 20 (the guard order's path search that frame), 120
#      (Guard attacking, its inner state) and 300 (Guard returning).
#   Each save: the load gives the saved CRC, every later frame's logic CRC with all its parts and every object's CRC are
#   those without the load, and so is every unit's exact position at the end.
#   4. With an old build given (one whose save has none of these, guard states of version 1): its retaliate save at frame
#      190 loads in this build with the CRC the old build itself got after loading it, and the game ends with the old
#      build's CRC.
# Logs: logs/guard-save-load/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600), AGENT_PORT (default 47820).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
OLD_APP="${3:-}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
PORT="${AGENT_PORT:-47820}"
LOG_DIR="${PROJECT_ROOT}/logs/guard-save-load"
MAP=GuardSaveLoad
FRAMES=400
RETALIATE_SAVE_FRAMES=(190 200)
GUARD_SAVE_FRAMES=(20 120 300)
OLD_SAVE_FRAME=190

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }
if [[ -n "${OLD_APP}" ]]; then
    [[ -x "${OLD_APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${OLD_APP}" >&2; exit 100; }
fi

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
# place <template> <dx> <dy> <name> <team>: a unit of that start position's team at start 1 + (dx, dy), named for
# the orders.
place() {
    local answer id
    answer="$(send "$(printf 'map.place\t%s\t%s\t%s\t0\t%s' "$1" \
        "$(python3 -c "print(${startX} + $2)")" "$(python3 -c "print(${startY} + $3)")" "$5")")"
    id="$(json 'j["object"]' <<<"${answer}")"
    send "$(printf 'selection.set\t%s' "${id}")" > /dev/null
    send "$(printf 'selection.property\tobjectName\tstring\t%s' "$4")" > /dev/null
}
place AmericaVehicleHumvee 0 -250 Scout teamStart1
place AmericaTankCrusader 300 -120 Guard teamStart1
place AmericaVehicleHumvee 500 -250 Line teamStart2
send "map.save_as	${MAP}	replace" > /dev/null
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""
check "the generated map is saved" "$([[ -f "${MAPS}/${MAP}/${MAP}.endmap" ]]; echo $?)"

orders="Scout,$(python3 -c "print(${startX} + 700)"),$(python3 -c "print(${startY} - 250)"),10"
UNITS='AmericaTankCrusader;AmericaVehicleHumvee'
gameArguments=(-testMapFrames "${FRAMES}" -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 1
    -testMapAIFaction FactionAmerica -testMapAIStart 2 -testMapAttackGround "${orders}" -testMapListObjects "${UNITS}"
    -testMapDeathLog)
guardOrder="Guard,$(python3 -c "print(${startX} + 300)"),$(python3 -c "print(${startY} - 120)"),5"

play() {  # app, log name, more game arguments
    local app="$1" name="$2"
    shift 2
    local home="${WORK}/home-${name}"
    mkdir -p "${home}/user/Maps" "${home}/user/Save"
    cp -R "${MAPS}/." "${home}/user/Maps/"
    if [[ -f "${WORK}/OldBuild.sav" ]]; then
        cp "${WORK}/OldBuild.sav" "${home}/user/Save/OldBuild.sav"
    fi
    ( cd "${app}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${home}" GENERALSX_USER_DATA_DIR="${home}/user" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "${home}/user/Maps/${MAP}/${MAP}.endmap" -testMapSeed 1 "${gameArguments[@]}" "$@" ) \
        > "${LOG_DIR}/${name}.log" 2>&1
    echo "exit $?" >> "${LOG_DIR}/${name}.log"
    grep -a -E "^TEST_MAP (attack_ground|save_load|logic_crc|ok|error)" "${LOG_DIR}/${name}.log" | sed "s/^/  ${name}: /"
}
# crcLines <log> <frame>: after that frame, every frame's logic CRC with its parts and every object's CRC. Not the
# update order line: it is the CRC of the sleepy update heap's array, which a load builds anew in another layout; the
# updates still run in one order (GameLogic's heap compares priority, object ID, module place: no ties).
crcLines() {
    grep -a -E "^TEST_MAP (frame_crc|object_crc) " "${LOG_DIR}/$1.log" |
        awk -v after="$2" '{ split($3, frame, "="); if (frame[2] + 0 > after) print }'
}
# positions <log>: each unit's CRC, exact position and angle, and velocity after the last frame.
positions() {
    grep -a -E "^TEST_MAP list_object " "${LOG_DIR}/$1.log" |
        sed -E 's/^TEST_MAP list_object (id=[0-9]+) .* (crc=[0-9A-F]+ exact=[^ ]+ velocity=[^ ]+) .*/\1 \2/'
}

# saves <plain log> <frames...> (the game's arguments in configuration): without a save, then a save and a load at
# each frame.
configuration=()
saves() {
    local plain="$1" frame name first
    shift
    for frame in "$@"; do
        name="${plain}Saved${frame}"
        play "${APP}" "${name}" ${configuration[@]+"${configuration[@]}"} -testMapCrcLog "1-${FRAMES}" -testMapSaveFrame "${frame}"
        check "${plain}, save at ${frame}: the load gives the saved CRC" \
            "$(line "${LOG_DIR}/${name}.log" "^TEST_MAP save_load frame=${frame} loaded_frame=${frame} crc_before=([0-9A-F]{8}) crc_after=\1 ")"
        first="$(diff <(crcLines "${plain}" "${frame}") <(crcLines "${name}" "${frame}") | grep -a -m1 -E '^[<>]' | cut -c1-160)"
        check "${plain}, save at ${frame}: every later frame's CRC (all parts) and every object's CRC are those without the load${first:+ (first difference: ${first})}" \
            "$([[ -n "$(crcLines "${plain}" "${frame}")" && -z "${first}" ]]; echo $?)"
        check "${plain}, save at ${frame}: every unit ends at the exact position it reaches without the load" \
            "$([[ -n "$(positions "${plain}")" && "$(positions "${plain}")" == "$(positions "${name}")" ]]; echo $?)"
    done
}
killsLine='^TEST_MAP death frame=[0-9]+ victim=[0-9]+ template=AmericaVehicleHumvee owner=player1 killer=[0-9]+ killer_template=AmericaTankCrusader '

# 2. Retaliate.
configuration=()
play "${APP}" Retaliate -testMapCrcLog "1-${FRAMES}"
check "Retaliate: the order is given (Scout drives)" \
    "$(line "${LOG_DIR}/Retaliate.log" '^TEST_MAP attack_ground frame=10 .* can_attack=possible_after_moving')"
check "Retaliate: Guard kills Line" "$(line "${LOG_DIR}/Retaliate.log" "${killsLine}")"
saves Retaliate "${RETALIATE_SAVE_FRAMES[@]}"

# 3. Guard.
configuration=(-testMapGuard "${guardOrder}")
play "${APP}" Guard ${configuration[@]+"${configuration[@]}"} -testMapCrcLog "1-${FRAMES}"
check "Guard: the guard order is given" "$(line "${LOG_DIR}/Guard.log" '^TEST_MAP guard frame=5 .* mode=normal')"
check "Guard: Guard kills Line" "$(line "${LOG_DIR}/Guard.log" "${killsLine}")"
saves Guard "${GUARD_SAVE_FRAMES[@]}"

# 4. An old build's save (retaliate).
if [[ -n "${OLD_APP}" ]]; then
    play "${OLD_APP}" OldBuild -testMapSaveFrame "${OLD_SAVE_FRAME}"
    cp "${WORK}/home-OldBuild/user/Save/TestMapSaveLoad.sav" "${WORK}/OldBuild.sav" 2>/dev/null
    oldLoaded="$(grep -a -E -o "^TEST_MAP save_load frame=${OLD_SAVE_FRAME} .* crc_after=[0-9A-F]{8}" "${LOG_DIR}/OldBuild.log" | sed 's/.*crc_after=//')"
    oldEnd="$(grep -a -E -o "^TEST_MAP logic_crc frame=${FRAMES} crc=[0-9A-F]{8}" "${LOG_DIR}/OldBuild.log" | sed 's/.*crc=//')"
    check "the old build saved and loaded its game (CRC after its load: ${oldLoaded:-none})" \
        "$([[ -n "${oldLoaded}" && -n "${oldEnd}" && -f "${WORK}/OldBuild.sav" ]]; echo $?)"
    play "${APP}" OldSave -testMapSaveFrame "${OLD_SAVE_FRAME}" -testMapLoadFile OldBuild.sav
    check "the old save loads with the CRC the old build got from it" \
        "$(line "${LOG_DIR}/OldSave.log" "^TEST_MAP save_load frame=${OLD_SAVE_FRAME} loaded_frame=${OLD_SAVE_FRAME} .* crc_after=${oldLoaded:-none} file='OldBuild.sav'")"
    check "the game goes on from the old save as the old build did (CRC ${oldEnd:-none} at frame ${FRAMES})" \
        "$(line "${LOG_DIR}/OldSave.log" "^TEST_MAP logic_crc frame=${FRAMES} crc=${oldEnd:-none}$")"
fi

echo "-- ${fail} failed"
exit "${fail}"
