#!/usr/bin/env bash
# Headless test (macOS): a game with a computer player goes on after a save and a load exactly as without them.
#
# Usage:
#   ./scripts/qa/maps/run-ai-save-load-test-macos.sh [GeneralsXZH.app] [end-editor-cli] [old END.app]
#
# The AI's live groups (AIGroup: the units a command was given to stay in its group until they get another one) are
# in the logic CRC (AI::crc) and steer the units (a group's speed and centre), but no save kept them, nor the skirmish
# AI's current enemy and when it looks for one again, nor when the AI checks its supply centres again (EA's original
# code saves none of them): after a load the CRC's ai= part differed at once and the game went another way (Tournament
# Desert with a hard AI: the random seed 92 frames after a load at 5400, the objects 3 frames later).
#   1. With STOCK_MAP_CHECK=1 (not yet in CI: the pathfinder part is still open): Tournament Desert (MapsZH.big; nothing from the game is written into the repository), one hard AI, played to
#      frame 9000 without a save and with a save and a load at frame 5400: the load gives the saved CRC, and every
#      frame's logic CRC with all its parts (TEST_MAP frame_crc) and every object's CRC from 5401 on are the same.
#   2. A generated map (end-editor-cli, by text): a power plant of the computer player at its start position (its
#      skirmish scripts put its objects into a group at the start); a save and a load at frame 30: the same CRC at the
#      load and in frames 31-60.
#   3. With an old build given (one whose save has no AI groups, AI save version 2): its save of the generated map at
#      frame 30 loads in this build with the CRC the old build itself got after loading it, and at frame 60 the logic
#      CRC is the old build's.
# Logs: logs/ai-save-load/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 900), AGENT_PORT (default 47817), STOCK_MAP_CHECK (1: check 1 too).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
OLD_APP="${3:-}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-900}"
PORT="${AGENT_PORT:-47817}"
LOG_DIR="${PROJECT_ROOT}/logs/ai-save-load"
STOCK_MAP='Maps\Tournament Desert\Tournament Desert.map'
STOCK_SAVE_FRAME=5400
STOCK_FRAMES=9000
SMALL_MAP=AiGroupSave
SMALL_SAVE_FRAME=30
SMALL_FRAMES=60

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

# The generated map, into a folder every run's user maps get.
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
send "$(printf 'map.new\t%s\t160\t120\t30\t10\t%s\t2' "${SMALL_MAP}" "${texture}")" > /dev/null
read -r startX startY <<<"$(curl -s "${A}/map/objects" | json '" ".join(str(o[k]) for o in j["objects"] if o["start"] == 2 for k in ("x", "y"))')"
send "$(printf 'map.place\tAmericaPowerPlant\t%s\t%s\t0\tteamStart2' "${startX}" "$(python3 -c "print(${startY} - 400)")")" > /dev/null
send "map.save_as	${SMALL_MAP}	replace" > /dev/null
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""
check "the generated map is saved" "$([[ -f "${MAPS}/${SMALL_MAP}/${SMALL_MAP}.endmap" ]]; echo $?)"

play() {  # app, log name, map, more game arguments
    local app="$1" name="$2" map="$3"
    shift 3
    local home="${WORK}/home-${name}"
    mkdir -p "${home}/user/Maps" "${home}/user/Save"
    cp -R "${MAPS}/." "${home}/user/Maps/"
    if [[ "${map}" == "${SMALL_MAP}" ]]; then
        map="${home}/user/Maps/${SMALL_MAP}/${SMALL_MAP}.endmap"
    fi
    if [[ -f "${WORK}/OldBuild.sav" ]]; then
        cp "${WORK}/OldBuild.sav" "${home}/user/Save/OldBuild.sav"
    fi
    ( cd "${app}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${home}" GENERALSX_USER_DATA_DIR="${home}/user" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${map}" \
          -testMapSeed 1 "$@" ) > "${LOG_DIR}/${name}.log" 2>&1
    echo "exit $?" >> "${LOG_DIR}/${name}.log"
    grep -a -E "^TEST_MAP (save_load|logic_crc|ok|error)" "${LOG_DIR}/${name}.log" | sed "s/^/  ${name}: /"
}
# crcLines <log>: every frame's logic CRC with its parts, then every object's CRC. Not the update order line: it is the
# CRC of the sleepy update heap's array, which a load builds anew in another layout; the updates still run in one order
# (GameLogic's heap compares priority, object ID, module place: no ties).
crcLines() {
    grep -a -E "^TEST_MAP (frame_crc|object_crc) " "${LOG_DIR}/$1.log"
}
sameCrc() {  # label, log without the save, log with it, save frame
    local label="$1" plain="$2" saved="$3" frame="$4"
    check "${label}: the load at frame ${frame} gives the saved CRC" \
        "$(line "${LOG_DIR}/${saved}.log" "^TEST_MAP save_load frame=${frame} loaded_frame=${frame} crc_before=([0-9A-F]{8}) crc_after=\1 ")"
    local first
    first="$(diff <(crcLines "${plain}") <(crcLines "${saved}") | grep -a -m1 -E '^[<>]' | cut -c1-160)"
    check "${label}: every frame's CRC (all parts) and every object's CRC after the load are those without it${first:+ (first difference: ${first})}" \
        "$([[ -n "$(crcLines "${plain}")" && -z "${first}" ]]; echo $?)"
}

# 1. Tournament Desert, a hard AI: only with STOCK_MAP_CHECK=1 for now. The AI part holds (the load and frames 5401-5441
# match), but the pathfinder's state after a load is not yet the saved one: at frame 5441 Battlemaster #171's search
# from 901,2263 to 985,1515 examines 673 cells without the load and 671 after it, and the game goes another way.
if [[ "${STOCK_MAP_CHECK:-0}" == 1 ]]; then
    stockArguments=(-testMapFrames "${STOCK_FRAMES}" -testMapAI 1 -testMapAIDifficulty hard
        -testMapCrcLog "$((STOCK_SAVE_FRAME + 1))-${STOCK_FRAMES}")
    play "${APP}" StockPlain "${STOCK_MAP}" "${stockArguments[@]}"
    play "${APP}" StockSaved "${STOCK_MAP}" "${stockArguments[@]}" -testMapSaveFrame "${STOCK_SAVE_FRAME}"
    sameCrc "Tournament Desert" StockPlain StockSaved "${STOCK_SAVE_FRAME}"
fi

# 2. The generated map.
smallArguments=(-testMapFrames "${SMALL_FRAMES}" -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 1
    -testMapAIFaction FactionAmerica -testMapAIStart 2)
play "${APP}" SmallPlain "${SMALL_MAP}" "${smallArguments[@]}" -testMapCrcLog "$((SMALL_SAVE_FRAME + 1))-${SMALL_FRAMES}"
play "${APP}" SmallSaved "${SMALL_MAP}" "${smallArguments[@]}" -testMapCrcLog "$((SMALL_SAVE_FRAME + 1))-${SMALL_FRAMES}" \
    -testMapSaveFrame "${SMALL_SAVE_FRAME}"
sameCrc "${SMALL_MAP}" SmallPlain SmallSaved "${SMALL_SAVE_FRAME}"

# 3. An old build's save.
if [[ -n "${OLD_APP}" ]]; then
    play "${OLD_APP}" OldBuild "${SMALL_MAP}" "${smallArguments[@]}" -testMapSaveFrame "${SMALL_SAVE_FRAME}"
    cp "${WORK}/home-OldBuild/user/Save/TestMapSaveLoad.sav" "${WORK}/OldBuild.sav" 2>/dev/null
    oldLoaded="$(grep -a -E -o "^TEST_MAP save_load frame=${SMALL_SAVE_FRAME} .* crc_after=[0-9A-F]{8}" "${LOG_DIR}/OldBuild.log" | sed 's/.*crc_after=//')"
    oldEnd="$(grep -a -E -o "^TEST_MAP logic_crc frame=${SMALL_FRAMES} crc=[0-9A-F]{8}" "${LOG_DIR}/OldBuild.log" | sed 's/.*crc=//')"
    check "the old build saved and loaded its game (CRC after its load: ${oldLoaded:-none})" \
        "$([[ -n "${oldLoaded}" && -n "${oldEnd}" && -f "${WORK}/OldBuild.sav" ]]; echo $?)"
    play "${APP}" OldSave "${SMALL_MAP}" "${smallArguments[@]}" -testMapSaveFrame "${SMALL_SAVE_FRAME}" -testMapLoadFile OldBuild.sav
    check "the old save loads with the CRC the old build got from it" \
        "$(line "${LOG_DIR}/OldSave.log" "^TEST_MAP save_load frame=${SMALL_SAVE_FRAME} loaded_frame=${SMALL_SAVE_FRAME} .* crc_after=${oldLoaded:-none} file='OldBuild.sav'")"
    check "the game goes on from the old save as the old build did (CRC ${oldEnd:-none} at frame ${SMALL_FRAMES})" \
        "$(line "${LOG_DIR}/OldSave.log" "^TEST_MAP logic_crc frame=${SMALL_FRAMES} crc=${oldEnd:-none}$")"
fi

echo "-- ${fail} failed"
exit "${fail}"
