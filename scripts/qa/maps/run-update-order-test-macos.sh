#!/usr/bin/env bash
# Headless test (macOS): a game runs its objects' updates in the same order whatever the process played before it.
#
# Usage:
#   ./scripts/qa/maps/run-update-order-test-macos.sh [GeneralsXZH.app]
#
# The owner's Bay of Pigs game (17/12/2026, recorded on Windows) desynced from its replay at 18300 on every platform:
# the game had come after the shell map, the replay's playback (-replay) had not. Two updates of one object due in the
# same frame ran in the order of their module tags' name numbers (NameKey), and a name gets its number when the
# process first meets it: the tags of a map's own objects (its map.ini) got other numbers after the shell map.
#
# update-order/scripts.json places objects of scripts/qa/maps/shipyard/map.ini (END's tech shipyard and ships, before
# the map's own objects) and of the game's INI on Tournament Desert (MapsZH.big; nothing from the game is written into
# the repository), with that map.ini. The game
# plays it headless twice, alone and after the shell map (-testMapFirstMap 'Maps\ShellMapMD\ShellMapMD.map', as a
# played game comes after it), with -testMapCrcLog: every frame's update order (TEST_MAP update_order,
# GameLogic::getUpdateOrderCRC) and logic CRC (TEST_MAP frame_crc) must be the same in both runs.
# Logs: logs/update-order/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=300
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
LOG_DIR="${PROJECT_ROOT}/logs/update-order"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
MAP_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps/UpdateOrderTest"
mkdir -p "${MAP_DIR}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${MAP_DIR}/UpdateOrderTest.map" \
    "${PROJECT_ROOT}/scripts/qa/maps/update-order/scripts.json" || exit 100
cp "${PROJECT_ROOT}/scripts/qa/maps/shipyard/map.ini" "${MAP_DIR}/map.ini"

play() {  # log name, more game arguments
    local log="${LOG_DIR}/$1.log"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap UpdateOrderTest -testMapFrames "${FRAMES}" \
          -testMapSeed 1 -testMapCrcLog "1-${FRAMES}" "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}
play Alone
play AfterShellMap -testMapFirstMap 'Maps\ShellMapMD\ShellMapMD.map'

python3 -I "${PROJECT_ROOT}/scripts/qa/maps/update-order/compare_runs.py" "${LOG_DIR}/Alone.log" "${LOG_DIR}/AfterShellMap.log" "${FRAMES}"
