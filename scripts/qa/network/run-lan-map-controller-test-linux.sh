#!/usr/bin/env bash
# The LAN game test of a slot the map drives (Linux, CI): a computer whose slot rule's controller is "map" is a plain
# AIPlayer (GameNetwork/GameStartSlotRules.h, drivesWithSkirmishAI) on every instance of a LAN game, and the game stays
# in sync. The map is made with the END Editor's agent commands (scripts/qa/network/build_map_controller_lan_map.py):
# 2 humans (the host and a joiner, team 1) and the map's computer (team 2) whose Crusader fights the host's
# Battlemaster by itself; then run-lan-test-linux.sh plays it between two headless game instances in Docker
# containers (the joiner gets the map from the host) and compares their logic CRCs. Checked here too: every instance
# seats the computer by the map's rules (slot 3, start position 3, team 2) and, at the end, the computer owns no more
# objects than the map gave it (it built nothing).
#
#   ./scripts/qa/network/run-lan-map-controller-test-linux.sh <END binary> <end-editor-cli>
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH, LAN_DOCKER_IMAGE (default generalsx/linux-builder:latest; the
# map builder runs in it too), LAN_FRAMES (default 3000). Logs: logs/lan-test/map-controller/.
# Exit code: number of failed checks.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 2 ]] || { echo "usage: $0 <END binary> <end-editor-cli>" >&2; exit 100; }
GAME="$1"
CLI="$2"
IMAGE="${LAN_DOCKER_IMAGE:-generalsx/linux-builder:latest}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
MAPS="${PROJECT_ROOT}/build/lan-map-controller-maps"
NAME=map-controller
LOG_DIR="${PROJECT_ROOT}/logs/lan-test/${NAME}"
rm -rf "${MAPS}" && mkdir -p "${MAPS}" "${PROJECT_ROOT}/logs/lan-test"

build_log="${PROJECT_ROOT}/logs/lan-test/build-map-controller-map.log"
docker run --rm --user "$(id -u):$(id -g)" --memory 8g --memory-swap 8g --cpus 4 -e HOME=/tmp -v "${PROJECT_ROOT}:${PROJECT_ROOT}" -v "${ZH_DATA}:${ZH_DATA}:ro" \
    -v "${GEN_DATA}:${GEN_DATA}:ro" -w "${PROJECT_ROOT}" "${IMAGE}" \
    "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-1800}" python3 -I scripts/qa/network/build_map_controller_lan_map.py "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${MAPS}" > "${build_log}" 2>&1
computer_objects="$(sed -n -E 's/^computer_objects=([0-9]+)$/\1/p' "${build_log}")"
if [[ -z "${computer_objects}" ]] || ! ls "${MAPS}"/*/*.endmap > /dev/null 2>&1; then
    echo "FAIL  the map-controller LAN map was not made (${build_log})"
    tail -20 "${build_log}"
    exit 1
fi

env LAN_MAP="mapcontrollerlan.endmap" LAN_PLAYERS=2 LAN_AI= "LAN_SLOTS=FactionAmerica:1:1;FactionChina:2:1;FactionGLA:3:2" \
    LAN_FRAMES="${LAN_FRAMES:-3000}" "${PROJECT_ROOT}/scripts/qa/network/run-lan-test-linux.sh" "${GAME}" "${MAPS}" "${NAME}"
fail=$?

check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  ${NAME}: $1"; else echo "FAIL  ${NAME}: $1"; fail=$((fail + 1)); fi
}
for log in "${LOG_DIR}"/*.log; do
    player="$(basename "${log}" .log)"
    check "${player}: the map's computer in slot 3, at start position 3, team 2" \
        "$(grep -a -q -E '^LAN_TEST slot index=2 kind=computer .* faction=FactionGLA start=3 team=2 ' "${log}"; echo $?)"
    # The computer is the player of side GLA (the humans are USA and China).
    owned="$(grep -a -E '^LAN_TEST player index=[0-9]+ .* side=GLA ' "${log}" | tail -1 | sed -E 's/.* objects=([0-9]+) .*/\1/')"
    check "${player}: the map's computer built nothing (${owned:-none} objects, the map gave ${computer_objects})" \
        "$([[ -n "${owned}" && "${owned}" -le "${computer_objects}" ]]; echo $?)"
done
exit "${fail}"
