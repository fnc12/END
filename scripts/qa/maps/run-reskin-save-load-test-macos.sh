#!/usr/bin/env bash
# Headless test (macOS): a reskinned unit's weapons go on after a save and a load exactly as without them.
#
# Usage:
#   ./scripts/qa/maps/run-reskin-save-load-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# A save names the template of each object's weapon set and a load looks the set up in it. The weapon sets of an
# ObjectReskin are copies of the reskinned template's (ThingTemplate::copyFrom), and they kept naming that template: a
# GLAVehicleTechnicalChassisTwo's set was saved as GLAVehicleTechnicalChassisOne's. After the load the Technical held
# the other template's set, and when a flag of its weapon set changed without changing the set (it became a veteran)
# it took its own set again with new weapons: a full clip, a new reload. The game without the load kept its weapons,
# so the Technical's CRC differed from then on (the corridors map's waves, a Technical of a GLA wave).
#
#   1. A generated map (end-editor-cli, by text) of 200 by 200 cells, next to start position 1: a
#      GLAVehicleTechnicalChassisTwo of the local player (Gunner) and three enemy Rangers of start position 2 at 10% of
#      their health, 130 to 150 units east (in the Technical's range, out of theirs). Gunner shoots them on its own; the
#      third kill makes it a veteran (ExperienceRequired 0 50 75 150, a Ranger is worth 20).
#   2. The game without a save, then with a save and a load after the first kill: the load gives the saved CRC, every
#      later frame's logic CRC with all its parts and every object's CRC are those without the load, and Gunner ends a
#      veteran at the exact position it has without the load.
# Logs: logs/reskin-save-load/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600), AGENT_PORT (default 47821).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
PORT="${AGENT_PORT:-47821}"
LOG_DIR="${PROJECT_ROOT}/logs/reskin-save-load"
MAP=ReskinSaveLoad
TECHNICAL=GLAVehicleTechnicalChassisTwo
FRAMES=450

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
# place <template> <dx> <dy> <name> <team> [<health %>]: a unit of that start position's team at start 1 + (dx, dy).
place() {
    local answer id
    answer="$(send "$(printf 'map.place\t%s\t%s\t%s\t0\t%s' "$1" \
        "$(python3 -c "print(${startX} + $2)")" "$(python3 -c "print(${startY} + $3)")" "$5")")"
    id="$(json 'j["object"]' <<<"${answer}")"
    send "$(printf 'selection.set\t%s' "${id}")" > /dev/null
    send "$(printf 'selection.property\tobjectName\tstring\t%s' "$4")" > /dev/null
    if [[ -n "${6:-}" ]]; then
        send "$(printf 'selection.property\tobjectInitialHealth\tint\t%s' "$6")" > /dev/null
    fi
}
place "${TECHNICAL}" 0 -250 Gunner teamStart1
place AmericaInfantryRanger 130 -230 Target1 teamStart2 10
place AmericaInfantryRanger 140 -250 Target2 teamStart2 10
place AmericaInfantryRanger 150 -270 Target3 teamStart2 10
send "map.save_as	${MAP}	replace" > /dev/null
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""
check "the generated map is saved" "$([[ -f "${MAPS}/${MAP}/${MAP}.endmap" ]]; echo $?)"

gameArguments=(-testMapFrames "${FRAMES}" -testMapFaction FactionGLA -testMapStart 1 -testMapAI 1
    -testMapAIFaction FactionAmerica -testMapAIStart 2 -testMapListObjects "${TECHNICAL};AmericaInfantryRanger"
    -testMapDeathLog -testMapCrcLog "1-${FRAMES}")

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
    grep -a -E "^TEST_MAP (death|save_load|logic_crc|ok|error)" "${LOG_DIR}/${name}.log" | sed "s/^/  ${name}: /"
}
# crcLines <log> <frame>: after that frame, every frame's logic CRC with its parts and every object's CRC.
crcLines() {
    grep -a -E "^TEST_MAP (frame_crc|object_crc) " "${LOG_DIR}/$1.log" |
        awk -v after="$2" '{ split($3, frame, "="); if (frame[2] + 0 > after) print }'
}
# positions <log>: each unit's CRC, exact position and angle, velocity and veterancy after the last frame.
positions() {
    grep -a -E "^TEST_MAP list_object " "${LOG_DIR}/$1.log" |
        sed -E 's/^TEST_MAP list_object (id=[0-9]+) .* (crc=[0-9A-F]+ exact=[^ ]+ velocity=[^ ]+) .* (veterancy=[0-9]+) .*/\1 \2 \3/'
}
# kills <log>: the frames Gunner killed at.
kills() {
    grep -a -E "^TEST_MAP death .* template=AmericaInfantryRanger .* killer_template=${TECHNICAL} " "${LOG_DIR}/$1.log" |
        sed -E 's/^TEST_MAP death frame=([0-9]+) .*/\1/'
}

# 2. Without a save, then with a save and a load after the first kill.
play Plain
read -r first second third <<<"$(kills Plain | tr '\n' ' ')"
check "Gunner kills the three Rangers on its own (frames ${first:-none} ${second:-none} ${third:-none})" \
    "$([[ -n "${third:-}" ]]; echo $?)"
check "Gunner is a veteran at the end" \
    "$(line "${LOG_DIR}/Plain.log" "^TEST_MAP list_object .* template=${TECHNICAL} .* veterancy=1 ")"
saveFrame=$(( ${first:-100} + 5 ))
check "the save comes before the third kill (frame ${saveFrame})" "$([[ "${saveFrame}" -lt "${third:-0}" ]]; echo $?)"
name="Saved${saveFrame}"
play "${name}" -testMapSaveFrame "${saveFrame}"
check "save at ${saveFrame}: the load gives the saved CRC" \
    "$(line "${LOG_DIR}/${name}.log" "^TEST_MAP save_load frame=${saveFrame} loaded_frame=${saveFrame} crc_before=([0-9A-F]{8}) crc_after=\1 ")"
difference="$(diff <(crcLines Plain "${saveFrame}") <(crcLines "${name}" "${saveFrame}") | grep -a -m1 -E '^[<>]' | cut -c1-160)"
check "save at ${saveFrame}: every later frame's CRC (all parts) and every object's CRC are those without the load${difference:+ (first difference: ${difference})}" \
    "$([[ -n "$(crcLines Plain "${saveFrame}")" && -z "${difference}" ]]; echo $?)"
check "save at ${saveFrame}: every unit ends where and as it ends without the load (Gunner a veteran)" \
    "$([[ -n "$(positions Plain)" && "$(positions Plain)" == "$(positions "${name}")" ]]; echo $?)"

echo "-- ${fail} failed"
exit "${fail}"
