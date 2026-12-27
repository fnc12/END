#!/usr/bin/env bash
# Headless test (macOS): a fight goes on after a save and a load exactly as without them.
#
# Usage:
#   ./scripts/qa/maps/run-fight-save-load-test-macos.sh [GeneralsXZH.app] [end-editor-cli] [old END.app]
#
# Things that steer a fight were not in a save, so after a load the game went another way than without
# the load (the logic CRC right after the load was the same):
#   - the damage of shots fired but not dealt yet (a Humvee's gun hits a few frames after it fires, WeaponStore):
#     the load lost it, the target kept that health and the shooter's next shot came at another frame;
#   - the pathfinder's zones (which cells a unit can reach from which): a load calculated them anew for the whole
#     map, where the saved game had them as the structures placed at the start changed them, and a path search
#     later looked at other cells (Pathfinder::cumulativeCellsAllocated in the AI CRC differed on one frame);
#   - whether the partition updated since the map was reset (PartitionManager): before its first update every object
#     counts as shrouded to a human player's unit, so in the first frame after the load an idle unit found no target.
#
#   1. A generated map (end-editor-cli, by text) of 200 by 200 cells, next to start position 1: a Humvee (Scout), a
#      Crusader (Guard) behind it, and an enemy Humvee (Line, of start position 2) to the east. At frame 10 Scout is
#      ordered to force-attack the ground far past Line (-testMapAttackGround): it drives up to Line, they shoot at
#      each other, Guard joins in and kills Line (-testMapDeathLog).
#   2. The game without a save, then with a save and a load at each frame of SAVE_FRAMES: frame 20 (the zones: a path
#      search at frame 187 looked at other cells), 172 (Guard looks for a target in the first frame after the load,
#      before the partition's update) and 182 (Line's shot at Scout in flight). Each of them went another way without
#      its fix. The load gives the saved CRC, and every later frame's logic CRC with all its parts and every object's
#      CRC are those without the load, and so is every unit's exact position at the end.
#   3. With an old build given (one whose save has none of these): its save at frame 182 loads in this build with the
#      CRC the old build itself got after loading it, and the game ends with the old build's CRC.
# Logs: logs/fight-save-load/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600), AGENT_PORT (default 47819).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
OLD_APP="${3:-}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
PORT="${AGENT_PORT:-47819}"
LOG_DIR="${PROJECT_ROOT}/logs/fight-save-load"
MAP=FightSaveLoad
FRAMES=360
SAVE_FRAMES=(20 172 182)
OLD_SAVE_FRAME=182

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

# 2. Without a save, then with a save and a load at each frame.
play "${APP}" Plain -testMapCrcLog "1-${FRAMES}"
check "the order is given (Scout drives)" \
    "$(line "${LOG_DIR}/Plain.log" '^TEST_MAP attack_ground frame=10 .* can_attack=possible_after_moving')"
check "they fight: Guard kills Line" \
    "$(line "${LOG_DIR}/Plain.log" '^TEST_MAP death frame=[0-9]+ victim=[0-9]+ template=AmericaVehicleHumvee owner=player1 killer=[0-9]+ killer_template=AmericaTankCrusader ')"
for frame in "${SAVE_FRAMES[@]}"; do
    name="Saved${frame}"
    play "${APP}" "${name}" -testMapCrcLog "1-${FRAMES}" -testMapSaveFrame "${frame}"
    check "save at ${frame}: the load gives the saved CRC" \
        "$(line "${LOG_DIR}/${name}.log" "^TEST_MAP save_load frame=${frame} loaded_frame=${frame} crc_before=([0-9A-F]{8}) crc_after=\1 ")"
    first="$(diff <(crcLines Plain "${frame}") <(crcLines "${name}" "${frame}") | grep -a -m1 -E '^[<>]' | cut -c1-160)"
    check "save at ${frame}: every later frame's CRC (all parts) and every object's CRC are those without the load${first:+ (first difference: ${first})}" \
        "$([[ -n "$(crcLines Plain "${frame}")" && -z "${first}" ]]; echo $?)"
    check "save at ${frame}: every unit ends at the exact position it reaches without the load" \
        "$([[ -n "$(positions Plain)" && "$(positions Plain)" == "$(positions "${name}")" ]]; echo $?)"
done

# 3. An old build's save.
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
