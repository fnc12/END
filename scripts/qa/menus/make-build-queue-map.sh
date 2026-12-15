#!/usr/bin/env bash
# The map of the build queue checks (run-build-queue-checks-macos.sh): the tech shipyard's test map
# (scripts/qa/maps/shipyard/build_test_map.py, made with the END Editor's agent commands from the player's own game data)
# with the EA scripts of build-queue/setup.json: at the start the west shipyard ShipyardW1 is given to player0 (the
# local player, USA) and a Barracks, a War Factory ("Factory"), a Power Plant and a Strategy Center are spawned for it.
#
#   ./scripts/qa/menus/make-build-queue-map.sh <end-editor-cli> <out dir>
#
# Writes <out dir>/BuildQueueTest/ (BuildQueueTest.map, map.ini, map.str). Game data: CNC_GENERALS_ZH_PATH /
# CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals). Exit code 0 when the map is written.
set -euo pipefail

CLI="${1:?usage: make-build-queue-map.sh <end-editor-cli> <out dir>}"
OUT="${2:?usage: make-build-queue-map.sh <end-editor-cli> <out dir>}"
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)"
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

python3 -I "${PROJECT_ROOT}/scripts/qa/maps/shipyard/build_test_map.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${WORK}" >"${WORK}/build.log" 2>&1 ||
    { cat "${WORK}/build.log" >&2; exit 1; }
mkdir -p "${OUT}/BuildQueueTest"
python3 -I "${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py" "${WORK}/ShipyardTest.map" \
    "${OUT}/BuildQueueTest/BuildQueueTest.map" "${PROJECT_ROOT}/scripts/qa/menus/build-queue/setup.json"
cp "${WORK}/map.ini" "${WORK}/map.str" "${OUT}/BuildQueueTest/"
echo "${OUT}/BuildQueueTest/BuildQueueTest.map"
