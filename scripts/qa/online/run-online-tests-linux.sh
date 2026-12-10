#!/usr/bin/env bash
# The online game tests (Linux, CI): headless game instances, each in a container of its own network, play
# the Hormuz map through a local END relay server (scripts/qa/online/run-online-test-linux.sh):
#   relay    2 humans + 1 computer, the joiner gets the map through the relay, both give orders, 1500 frames
#   latency  4 humans, the relay adds 75 ms per pass (150 ms between players): the run-ahead must stay at most 12
#            frames (400 ms of input delay; it was 23 before the direct routing) and the game at 28 frames per second
#   bad-net  3 humans, the relay adds 100 ms per pass (200 ms between players) +-40 ms jitter and a 300 ms stall on
#            1% of its frames, while a stranger in the room sprays malformed lobby and game packets, 1500 frames
#
#   ./scripts/qa/online/run-online-tests-linux.sh <GeneralsXZH binary> <maps folder>
#
# The relay server is private (fnc12/end-server). END_SERVER_BINARY names a built end-server; otherwise it is
# built from END_SERVER_SOURCE (default /mnt/data/ci/end-server, a checkout on casablanca) into build/end-server.
# Without either, the tests are skipped (a notice, exit 0): forks and machines without the server's code.
# Exit code: number of failed checks.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 2 ]] || { echo "usage: $0 <GeneralsXZH binary> <maps folder>" >&2; exit 100; }
GAME="$1"
MAPS="$2"
SERVER="${END_SERVER_BINARY:-}"
if [[ -z "${SERVER}" ]]; then
    SOURCE="${END_SERVER_SOURCE:-/mnt/data/ci/end-server}"
    if [[ ! -f "${SOURCE}/CMakeLists.txt" ]]; then
        echo "SKIP  online tests: no END relay server (END_SERVER_BINARY, or its source in END_SERVER_SOURCE=${SOURCE})"
        exit 0
    fi
    mkdir -p "${PROJECT_ROOT}/logs/online-test"
    if ! { cmake -S "${SOURCE}" -B "${PROJECT_ROOT}/build/end-server" -DCMAKE_BUILD_TYPE=Release -DEND_SERVER_BUILD_TESTS=OFF \
            && nice -n 19 cmake --build "${PROJECT_ROOT}/build/end-server" -j 4; } > "${PROJECT_ROOT}/logs/online-test/build-server.log" 2>&1; then
        echo "FAIL  the END relay server did not build (logs/online-test/build-server.log)"
        tail -20 "${PROJECT_ROOT}/logs/online-test/build-server.log"
        exit 1
    fi
    SERVER="${PROJECT_ROOT}/build/end-server/end-server"
fi
export END_SERVER_BINARY="${SERVER}"

fail=0
run() {  # name, settings...
    local name="$1"
    shift
    env "$@" "${PROJECT_ROOT}/scripts/qa/online/run-online-test-linux.sh" "${GAME}" "${MAPS}" "${name}"
    fail=$((fail + $?))
}
run relay LAN_PLAYERS=2 LAN_AI=medium LAN_BOT=1 "LAN_SLOTS=FactionAmerica:1;FactionChina:3;FactionGLA:2" LAN_FRAMES=1500
run latency LAN_PLAYERS=4 LAN_AI= LAN_BOT=1 "LAN_SLOTS=FactionAmerica:1;FactionChina:2;FactionGLA:3;FactionAmerica:4" LAN_FRAMES=1500 \
    ONLINE_DELAY_MS=75 ONLINE_MAX_RUN_AHEAD=12 ONLINE_MIN_FPS=28
run bad-net LAN_PLAYERS=3 LAN_AI= LAN_BOT=1 "LAN_SLOTS=FactionAmerica:1;FactionChina:2;FactionGLA:3" LAN_FRAMES=1500 \
    ONLINE_DELAY_MS=100 ONLINE_JITTER_MS=40 ONLINE_STALL_PERCENT=1 ONLINE_STALL_MS=300 ONLINE_GARBAGE=60 \
    ONLINE_MAX_RUN_AHEAD=18
exit "${fail}"
