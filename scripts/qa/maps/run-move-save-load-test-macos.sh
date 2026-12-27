#!/usr/bin/env bash
# Headless test (macOS): units that drive, push each other aside and block each other go on after a save and a load
# exactly as without them.
#
# Usage:
#   ./scripts/qa/maps/run-move-save-load-test-macos.sh [GeneralsXZH.app] [end-editor-cli] [old END.app]
#
# A tank driving through a line of standing infantry tells them to move out of its way, two tanks driving at each
# other block each other, and the computer's dozer turns in place on its way. Four things that steer them were not
# in a save, so after a load the units went another way than in the game without the load (the logic CRC right after
# the load was the same):
#   - the pathfinder's cells units hold (their goals and positions): a load marked an infantryman moving out of the
#     way at its current cell and left a moving unit's position unmarked, and the tank found other cells free;
#   - a path's closest point last computed, which a unit that turns in place or creeps keeps steering at (Path);
#   - a unit's moving and blocked state (blocked, for how many frames, its speed limits, the path's frame);
#   - the frame the pathfinder calculates its zones next: a load placed the structures anew and marked the zones
#     dirty, they were calculated 300 frames later where the saved game did not, and that frame's path requests
#     went a frame later.
#
#   1. A generated map (end-editor-cli, by text) next to start position 1: a Crusader (Pusher), a line of 25 Rangers
#      across its way, three Humvees, and two Crusaders (Pusher2, Pusher3) to the east. At frame 10 Pusher is ordered to
#      force-attack the ground far to the east, Pusher2 and Pusher3 far to the west (-testMapAttackGround), so they
#      drive at each other; the computer player's dozer goes to build.
#   2. The game without a save, then with a save and a load at each frame of SAVE_FRAMES: frame 30 (Rangers moving out
#      of Pusher's way), 66 (the dozer turning in place), 96 (the zones calculated again at 396 after the load) and 126
#      (Pusher2 blocked by Pusher). Each of them went another way without its fix. The load gives the saved
#      CRC, and every later frame's logic CRC with all its parts and every object's CRC are those without the load,
#      and so is every unit's exact position at the end (-testMapListObjects).
#   3. With an old build given (one whose save has none of these, Pathfinder::xfer 2): its save at frame 30 loads in
#      this build with the CRC the old build itself got after loading it, and the game ends with the old build's CRC.
# Logs: logs/move-save-load/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600), AGENT_PORT (default 47818).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
OLD_APP="${3:-}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
PORT="${AGENT_PORT:-47818}"
LOG_DIR="${PROJECT_ROOT}/logs/move-save-load"
MAP=MoveSaveLoad
FRAMES=400
SAVE_FRAMES=(30 66 96 126)
OLD_SAVE_FRAME=30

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
send "$(printf 'map.new\t%s\t160\t120\t30\t10\t%s\t2' "${MAP}" "${texture}")" > /dev/null
read -r startX startY <<<"$(curl -s "${A}/map/objects" | json '" ".join(str(o[k]) for o in j["objects"] if o["start"] == 1 for k in ("x", "y"))')"
# place <template> <dx> <dy> <name>: a unit of start position 1 at its start + (dx, dy), named for the orders.
place() {
    local answer id
    answer="$(send "$(printf 'map.place\t%s\t%s\t%s\t0\tteamStart1' "$1" \
        "$(python3 -c "print(${startX} + $2)")" "$(python3 -c "print(${startY} + $3)")")")"
    id="$(json 'j["object"]' <<<"${answer}")"
    send "$(printf 'selection.set\t%s' "${id}")" > /dev/null
    send "$(printf 'selection.property\tobjectName\tstring\t%s' "$4")" > /dev/null
}
place AmericaTankCrusader 0 200 Pusher
ranger=0
for dy in $(seq 20 15 380); do
    ranger=$((ranger + 1))
    place AmericaInfantryRanger 150 "${dy}" "Ranger${ranger}"
done
place AmericaVehicleHumvee 260 200 Humvee1
place AmericaVehicleHumvee 260 160 Humvee2
place AmericaVehicleHumvee 260 240 Humvee3
place AmericaTankCrusader 500 200 Pusher2
place AmericaTankCrusader 520 230 Pusher3
send "map.save_as	${MAP}	replace" > /dev/null
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""
check "the generated map is saved" "$([[ -f "${MAPS}/${MAP}/${MAP}.endmap" ]]; echo $?)"

pusherY="$(python3 -c "print(${startY} + 200)")"
orders="Pusher,$(python3 -c "print(${startX} + 700)"),${pusherY},10"
orders="${orders};Pusher2,$(python3 -c "print(${startX} - 104)"),${pusherY},10"
orders="${orders};Pusher3,$(python3 -c "print(${startX} - 104)"),$(python3 -c "print(${startY} + 230)"),12"
UNITS='AmericaTankCrusader;AmericaInfantryRanger;AmericaVehicleHumvee;AmericaVehicleDozer'
gameArguments=(-testMapFrames "${FRAMES}" -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 1
    -testMapAIFaction FactionAmerica -testMapAIStart 2 -testMapAttackGround "${orders}" -testMapListObjects "${UNITS}")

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
check "the orders are given (three tanks drive)" \
    "$([[ "$(grep -a -c -E '^TEST_MAP attack_ground frame=1[02] .* can_attack=possible_after_moving' "${LOG_DIR}/Plain.log")" == 3 ]]; echo $?)"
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
