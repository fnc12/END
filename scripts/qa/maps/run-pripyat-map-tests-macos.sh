#!/usr/bin/env bash
# Headless test (macOS) of the community map "Pripyat V3" (1v1, by belzebubukas; CREDITS.md, "Community maps"), one
# of END's official maps in EndMaps.big.
#
# Usage:
#   ./scripts/qa/maps/run-pripyat-map-tests-macos.sh [END.app or GeneralsXZH.app] [end-editor-cli]
#
# 1. scripts/release/build-end-maps.sh makes EndMaps.big as a release does; it holds "Pripyat V3.endmap" (saved by the
#    editor from the author's map, his map.ini byte for byte and the credit in its readme.txt:
#    pripyat/build_pripyat_map.py) next to "Straight to Hormuz.endmap".
# 2. A copy of the app (an APFS clone, nothing is copied) gets that EndMaps.big, and with a throwaway user data folder:
#    - -listMaps lists the map in the END Maps tab as an official map, "Pripyat V3 (2)", from the archive;
#    - its name is the map's own string (mapName MAP:PripyatV3), not the file name;
#    - the game plays it headless from the archive (seed 1, -noaudio, one computer player, 600 frames): it starts as an
#      official 2-player skirmish map and runs to the end.
# 3. (17/12/2026) "Bay of Pigs", END's own 6-player map, ships in the same EndMaps.big since 0.1.6 (it was a user map):
#    -listMaps lists it in the END Maps tab, "Bay of Pigs (6)", from the archive; the game plays it from the archive
#    as an official map with five computer players, and its oil derricks pay the map's fixed $200.
# Logs: logs/pripyat-map/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600), FRAMES (default 600).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-/Applications/END.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-cli/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
FRAMES="${FRAMES:-600}"
LOG_DIR="${PROJECT_ROOT}/logs/pripyat-map"
NAME="Pripyat V3"
OFFICIAL_MAP="Maps\\${NAME}\\${NAME}.endmap"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
mkdir -p "${LOG_DIR}" "${WORK}/home" "${WORK}/user"
rm -f "${LOG_DIR}"/*.log

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}

# 1. EndMaps.big as the release makes it.
"${PROJECT_ROOT}/scripts/release/build-end-maps.sh" "${CLI}" "${WORK}/EndMaps.big" > "${LOG_DIR}/end-maps.log" 2>&1
check "EndMaps.big built (build-end-maps.sh)" "$?"
grep -E "^(FAIL|saved)" "${LOG_DIR}/end-maps.log" | sed 's/^/  /'
python3 -I "${PROJECT_ROOT}/scripts/tooling/build_big.py" list "${WORK}/EndMaps.big" > "${LOG_DIR}/end-maps-list.log" 2>&1
check "EndMaps.big holds Maps\\${NAME}\\${NAME}.endmap" "$(grep -q -F "${NAME}.endmap" "${LOG_DIR}/end-maps-list.log"; echo $?)"
check "EndMaps.big still holds Straight to Hormuz" "$(grep -q -F "Straight to Hormuz.endmap" "${LOG_DIR}/end-maps-list.log"; echo $?)"
[[ -s "${WORK}/EndMaps.big" ]] || { echo "Failed checks: ${fail}"; exit "${fail}"; }

# 2. The game with that archive.
cp -c -R "${APP}" "${WORK}/game.app" 2>/dev/null || cp -R "${APP}" "${WORK}/game.app"
cp -f "${WORK}/EndMaps.big" "${WORK}/game.app/Contents/Resources/EndMaps.big"
game() {  # log, arguments...
    local log="$1"
    shift
    ( cd "${WORK}/game.app/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${WORK}/home" \
      GENERALSX_USER_DATA_DIR="${WORK}/user" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio "$@" ) > "${LOG_DIR}/${log}.log" 2>&1
    echo "exit $?" >> "${LOG_DIR}/${log}.log"
}

game list-maps -listMaps -userDataDir "${WORK}/user"
grep -a -E "^LIST_MAPS (tab=END|map tab=END|ok)" "${LOG_DIR}/list-maps.log" | sed 's/^/  /'
check "-listMaps lists \"${NAME} (2)\" in the END Maps tab, from EndMaps.big" "$(grep -a -q -i -E \
    "^LIST_MAPS map tab=END players=2 name='${NAME} \(2\)' file='maps.pripyat v3.pripyat v3\.endmap'" \
    "${LOG_DIR}/list-maps.log"; echo $?)"
check "-listMaps ends with LIST_MAPS ok" "$(grep -a -q "^LIST_MAPS ok " "${LOG_DIR}/list-maps.log"; echo $?)"

game play -testMap "${OFFICIAL_MAP}" -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapFaction FactionAmerica \
    -testMapStart 1 -testMapAI 1
grep -a -E "^TEST_MAP (map_name|ok|error|logic_crc)" "${LOG_DIR}/play.log" | sed 's/^/  /'
check "\"${NAME}\" starts as an official map" "$(grep -a -q -E \
    "^TEST_MAP map_name lookup='MAP:PripyatV3' name='${NAME} \(2\)' official=yes$" "${LOG_DIR}/play.log"; echo $?)"
check "\"${NAME}\" runs ${FRAMES} frames as a skirmish with a computer player" "$(grep -a -q -E \
    "^TEST_MAP ok frames=${FRAMES} mode=skirmish" "${LOG_DIR}/play.log"; echo $?)"
check "no TEST_MAP error" "$(! grep -a -q "^TEST_MAP error" "${LOG_DIR}/play.log"; echo $?)"

# 3. Bay of Pigs from the same archive.
check "EndMaps.big holds Bay of Pigs" "$(grep -q -F "Bay of Pigs.endmap" "${LOG_DIR}/end-maps-list.log"; echo $?)"
check "-listMaps lists \"Bay of Pigs (6)\" in the END Maps tab, from EndMaps.big" "$(grep -a -q -i -E \
    "^LIST_MAPS map tab=END players=6 name='Bay of Pigs \(6\)' file='maps.bay of pigs.bay of pigs\.endmap'" \
    "${LOG_DIR}/list-maps.log"; echo $?)"
game play-bay-of-pigs -testMap "Maps\\Bay of Pigs\\Bay of Pigs.endmap" -testMapFrames "${FRAMES}" -testMapSeed 1 \
    -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 5
grep -a -E "^TEST_MAP (map_name|ok|error|deposit_amount)" "${LOG_DIR}/play-bay-of-pigs.log" | sed 's/^/  /'
check "\"Bay of Pigs\" starts as an official map" "$(grep -a -q -E \
    "^TEST_MAP map_name lookup='MAP:BayOfPigs' name='Bay of Pigs \(6\)' official=yes$" "${LOG_DIR}/play-bay-of-pigs.log"; echo $?)"
check "\"Bay of Pigs\" runs ${FRAMES} frames with five computer players" "$(grep -a -q -E \
    "^TEST_MAP ok frames=${FRAMES} mode=skirmish" "${LOG_DIR}/play-bay-of-pigs.log"; echo $?)"
check "\"Bay of Pigs\": an oil derrick pays the fixed \$200" "$(grep -a -q -E \
    "^TEST_MAP deposit_amount type=TechOilDerrick amount=200 " "${LOG_DIR}/play-bay-of-pigs.log"; echo $?)"
check "\"Bay of Pigs\": no TEST_MAP error" "$(! grep -a -q "^TEST_MAP error" "${LOG_DIR}/play-bay-of-pigs.log"; echo $?)"

echo "Failed checks: ${fail}"
exit "${fail}"
