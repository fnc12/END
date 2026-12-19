#!/usr/bin/env bash
# The LAN game tests of the Hormuz map (Linux, CI): the map is made with the END Editor's agent commands
# (scripts/qa/maps/hormuz/build_hormuz_map.py), then run-lan-test-linux.sh plays it between headless game instances
# in Docker containers on one bridge network:
#   two      2 humans + 2 computer players, the lobby's broadcasts, the joiner gets the map from the host, both humans
#            give orders through the network (-lanTestBot), 3000 frames; the host is a slim headless game (as a bot
#            host of the pool), the joiner loads the full data as a windowed game does (-headlessFullData): the
#            data the slim game skips must not change the simulation (equal CRCs)
#   four     4 humans, each joins the host by its address ("Direct Connect"), three get the map, 1500 frames; the
#            third loads the full data
#   observer 2 humans and an observer + 1 computer player, 1500 frames
#
#   ./scripts/qa/network/run-lan-tests-linux.sh <END binary> <end-editor-cli>
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH, LAN_DOCKER_IMAGE (default generalsx/linux-builder:latest; the
# map builder runs in it too), LAN_TEST_FRAMES_SCALE (1 = the frames above). Logs: logs/lan-test/<name>/.
# Exit code: number of failed checks.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 2 ]] || { echo "usage: $0 <END binary> <end-editor-cli>" >&2; exit 100; }
GAME="$1"
CLI="$2"
IMAGE="${LAN_DOCKER_IMAGE:-generalsx/linux-builder:latest}"
SCALE="${LAN_TEST_FRAMES_SCALE:-1}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
MAPS="${PROJECT_ROOT}/build/lan-maps"
rm -rf "${MAPS}" && mkdir -p "${MAPS}" "${PROJECT_ROOT}/logs/lan-test"

docker run --rm --user "$(id -u):$(id -g)" --memory 8g --memory-swap 8g --cpus 4 -e HOME=/tmp -v "${PROJECT_ROOT}:${PROJECT_ROOT}" -v "${ZH_DATA}:${ZH_DATA}:ro" \
    -v "${GEN_DATA}:${GEN_DATA}:ro" -w "${PROJECT_ROOT}" "${IMAGE}" \
    "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-1800}" python3 -I scripts/qa/maps/hormuz/build_hormuz_map.py "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${MAPS}" > "${PROJECT_ROOT}/logs/lan-test/build-map.log" 2>&1
if ! ls "${MAPS}"/*/*.endmap > /dev/null 2>&1; then
    echo "FAIL  the Hormuz map was not made (logs/lan-test/build-map.log)"
    tail -20 "${PROJECT_ROOT}/logs/lan-test/build-map.log"
    exit 1
fi

fail=0
run() {  # name, settings...
    local name="$1"
    shift
    env "$@" "${PROJECT_ROOT}/scripts/qa/network/run-lan-test-linux.sh" "${GAME}" "${MAPS}" "${name}"
    fail=$((fail + $?))
}
run two LAN_PLAYERS=2 "LAN_AI=medium;medium" LAN_BOT=1 LAN_FULL_DATA=1 "LAN_SLOTS=FactionAmerica:1;FactionChina:3;FactionGLA:2;FactionAmerica:4" \
    LAN_FRAMES=$((3000 * SCALE))
run four LAN_PLAYERS=4 LAN_AI= LAN_BOT=1 LAN_DIRECT=1 LAN_FULL_DATA=2 "LAN_SLOTS=FactionAmerica:1;FactionChina:2;FactionGLA:3;FactionAmerica:4" \
    LAN_FRAMES=$((1500 * SCALE))
run observer LAN_PLAYERS=3 LAN_AI=easy LAN_BOT=1 "LAN_SLOTS=FactionAmerica:1;Observer;FactionChina:3;FactionGLA:2" \
    LAN_FRAMES=$((1500 * SCALE))
exit "${fail}"
