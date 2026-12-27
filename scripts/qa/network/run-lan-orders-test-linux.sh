#!/usr/bin/env bash
# The LAN game test of the orders (Linux, CI; END-SANDWORM-PLAN.md 6.3): object.attack, object.stop and object.move_to
# are given at the same point of the same frame on every instance of a LAN game, also the orders of object events (a
# hit, a death), so the game stays in sync. The map is Tournament Desert with the trigger set and the waypoints of the
# headless test (scripts/qa/maps/end-triggers/orders.etg and orders.json): at map.init a Crusader, a Humvee and four
# Rangers appear for the player of slot 1 (the host) and a Humvee for the player of slot 2 (the joiner); the Crusader
# attacks the joiner's Humvee, a Ranger is told to attack the host's own Humvee (nothing: no forced attack), the
# others move or stop, and a Ranger inside a Transport gets orders it does not take.
# run-lan-test-linux.sh plays it between two headless game instances in Docker containers (the joiner gets the map
# from the host) and compares their logic CRCs. Checked here too: every instance counts 10 objects of the host's player
# (side America) and 2 of the joiner's (China: its Humvee was destroyed).
#
#   ./scripts/qa/network/run-lan-orders-test-linux.sh <END binary> <end-editor-cli>
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH, LAN_DOCKER_IMAGE (default generalsx/linux-builder:latest; the
# map is made in it too), LAN_FRAMES (default 900). Logs: logs/lan-test/orders/.
# Exit code: number of failed checks.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 2 ]] || { echo "usage: $0 <END binary> <end-editor-cli>" >&2; exit 100; }
GAME="$1"
CLI="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"
IMAGE="${LAN_DOCKER_IMAGE:-generalsx/linux-builder:latest}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
MAPS="${PROJECT_ROOT}/build/lan-orders-maps"
NAME=orders
LOG_DIR="${PROJECT_ROOT}/logs/lan-test/${NAME}"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/end-triggers"
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
rm -rf "${MAPS}" && mkdir -p "${MAPS}/OrdersLan" "${PROJECT_ROOT}/logs/lan-test"

build_log="${PROJECT_ROOT}/logs/lan-test/build-orders-map.log"
docker run --rm --user "$(id -u):$(id -g)" --memory 8g --memory-swap 8g --cpus 4 -e HOME=/tmp -v "${PROJECT_ROOT}:${PROJECT_ROOT}" -v "${ZH_DATA}:${ZH_DATA}:ro" \
    -w "${PROJECT_ROOT}" "${IMAGE}" bash -c '
        set -e
        python3 -I "$1" --extract "$2/MapsZH.big" "Maps\\Tournament Desert\\Tournament Desert.map" "$4/stock.map"
        mkdir -p "$4/source"
        python3 -I "$1" "$4/stock.map" "$4/source/source.map" "$3/orders.json"
        "$5" --end-map "$4/source/source.map" "$3/orders.etg" "$4/OrdersLan/OrdersLan.endmap"
        rm -rf "$4/stock.map" "$4/source"
    ' build-map "${TOOL}" "${ZH_DATA}" "${TEST_DIR}" "${MAPS}" "${CLI}" > "${build_log}" 2>&1
if ! ls "${MAPS}"/OrdersLan/OrdersLan.endmap > /dev/null 2>&1; then
    echo "FAIL  the orders LAN map was not made (${build_log})"
    tail -20 "${build_log}"
    exit 1
fi

env LAN_MAP="orderslan.endmap" LAN_PLAYERS=2 LAN_AI= "LAN_SLOTS=FactionAmerica:1:1;FactionChina:2:2" \
    LAN_FRAMES="${LAN_FRAMES:-900}" "${PROJECT_ROOT}/scripts/qa/network/run-lan-test-linux.sh" "${GAME}" "${MAPS}" "${NAME}"
fail=$?

check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  ${NAME}: $1"; else echo "FAIL  ${NAME}: $1"; fail=$((fail + 1)); fi
}
counts=()
for log in "${LOG_DIR}"/*.log; do
    player="$(basename "${log}" .log)"
    # The host is the player of side America, the joiner China. The host: its Command Center and dozer, the placed
    # Transport and Passenger, the 6 objects map.init creates for it. The joiner: its 2 starting objects; the Humvee
    # created for it (player(2)) was destroyed by the host's Crusader (its wreck, if any, is gone by then).
    host="$(grep -a -E '^LAN_TEST player index=[0-9]+ .* side=America ' "${log}" | tail -1 | sed -E 's/.* objects=([0-9]+) .*/\1/')"
    joiner="$(grep -a -E '^LAN_TEST player index=[0-9]+ .* side=China ' "${log}" | tail -1 | sed -E 's/.* objects=([0-9]+) .*/\1/')"
    check "${player}: the host's player has 2 + 2 + 6 objects (${host:-none})" "$([[ "${host}" == 10 ]]; echo $?)"
    check "${player}: the joiner's player has its 2 objects, the Humvee was destroyed (${joiner:-none})" \
        "$([[ "${joiner}" == 2 ]]; echo $?)"
    counts+=("${host:-none}/${joiner:-none}")
done
check "every instance counts the same objects of both players (${counts[*]})" \
    "$([[ ${#counts[@]} -ge 2 && "$(printf '%s\n' "${counts[@]}" | sort -u | wc -l | tr -d ' ')" == 1 ]]; echo $?)"
exit "${fail}"
