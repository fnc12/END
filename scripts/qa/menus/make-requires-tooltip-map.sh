#!/usr/bin/env bash
# The map of the "Requires:" tooltip check (run-requires-tooltip-checks-macos.sh): the tech shipyard's test map
# (scripts/qa/maps/shipyard/build_test_map.py, made with the END Editor's agent commands from the player's own game data)
# with the EA script of requires-tooltip/setup.json: at the start the west shipyard ShipyardW1 is given to player0 (the
# local player), who owns no War Factory and no Arms Dealer, so the ships' build buttons say what they require.
#
#   ./scripts/qa/menus/make-requires-tooltip-map.sh <end-editor-cli> <out dir>
#
# Writes <out dir>/RequiresTooltipTest/ (RequiresTooltipTest.map, map.ini, map.str). Game data: CNC_GENERALS_ZH_PATH /
# CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals). Exit code 0 when the map is written.
set -euo pipefail

CLI="${1:?usage: make-requires-tooltip-map.sh <end-editor-cli> <out dir>}"
OUT="${2:?usage: make-requires-tooltip-map.sh <end-editor-cli> <out dir>}"
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)"
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

python3 -I "${PROJECT_ROOT}/scripts/qa/maps/shipyard/build_test_map.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${WORK}" >"${WORK}/build.log" 2>&1 ||
    { cat "${WORK}/build.log" >&2; exit 1; }
mkdir -p "${OUT}/RequiresTooltipTest"
python3 -I "${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py" "${WORK}/ShipyardTest.map" \
    "${OUT}/RequiresTooltipTest/RequiresTooltipTest.map" "${PROJECT_ROOT}/scripts/qa/menus/requires-tooltip/setup.json"
cp "${WORK}/map.ini" "${WORK}/map.str" "${OUT}/RequiresTooltipTest/"
echo "${OUT}/RequiresTooltipTest/RequiresTooltipTest.map"
