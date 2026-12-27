#!/usr/bin/env bash
# The LAN game test of object.create (Linux, CI): the objects a map's triggers create are made the same way on every
# instance of a LAN game, so the game stays in sync. The map is Tournament Desert with the trigger set and the
# waypoints of the headless test (scripts/qa/maps/end-triggers/object-create.etg and object-create.json): at map.init
# two Rangers, Colonel Burton and a power plant appear for the player of slot 1 (the host). run-lan-test-linux.sh plays
# it between two headless game instances in Docker containers (the joiner gets the map from the host) and compares
# their logic CRCs. Checked here too: on every instance the host's player (side America) owns its 2 starting objects
# and the 4 created ones.
#
#   ./scripts/qa/network/run-lan-object-create-test-linux.sh <END binary> <end-editor-cli>
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH, LAN_DOCKER_IMAGE (default generalsx/linux-builder:latest; the
# map is made in it too), LAN_FRAMES (default 900). Logs: logs/lan-test/object-create/.
# Exit code: number of failed checks.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 2 ]] || { echo "usage: $0 <END binary> <end-editor-cli>" >&2; exit 100; }
GAME="$1"
CLI="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"
IMAGE="${LAN_DOCKER_IMAGE:-generalsx/linux-builder:latest}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
MAPS="${PROJECT_ROOT}/build/lan-object-create-maps"
NAME=object-create
LOG_DIR="${PROJECT_ROOT}/logs/lan-test/${NAME}"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/end-triggers"
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
rm -rf "${MAPS}" && mkdir -p "${MAPS}/ObjectCreateLan" "${PROJECT_ROOT}/logs/lan-test"

build_log="${PROJECT_ROOT}/logs/lan-test/build-object-create-map.log"
docker run --rm --user "$(id -u):$(id -g)" --memory 8g --memory-swap 8g --cpus 4 -e HOME=/tmp -v "${PROJECT_ROOT}:${PROJECT_ROOT}" -v "${ZH_DATA}:${ZH_DATA}:ro" \
    -w "${PROJECT_ROOT}" "${IMAGE}" bash -c '
        set -e
        python3 -I "$1" --extract "$2/MapsZH.big" "Maps\\Tournament Desert\\Tournament Desert.map" "$4/stock.map"
        mkdir -p "$4/source"
        python3 -I "$1" "$4/stock.map" "$4/source/source.map" "$3/object-create.json"
        "$5" --end-map "$4/source/source.map" "$3/object-create.etg" "$4/ObjectCreateLan/ObjectCreateLan.endmap"
        rm -rf "$4/stock.map" "$4/source"
    ' build-map "${TOOL}" "${ZH_DATA}" "${TEST_DIR}" "${MAPS}" "${CLI}" > "${build_log}" 2>&1
if ! ls "${MAPS}"/ObjectCreateLan/ObjectCreateLan.endmap > /dev/null 2>&1; then
    echo "FAIL  the object.create LAN map was not made (${build_log})"
    tail -20 "${build_log}"
    exit 1
fi

env LAN_MAP="objectcreatelan.endmap" LAN_PLAYERS=2 LAN_AI= "LAN_SLOTS=FactionAmerica:1:1;FactionChina:2:2" \
    LAN_FRAMES="${LAN_FRAMES:-900}" "${PROJECT_ROOT}/scripts/qa/network/run-lan-test-linux.sh" "${GAME}" "${MAPS}" "${NAME}"
fail=$?

check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  ${NAME}: $1"; else echo "FAIL  ${NAME}: $1"; fail=$((fail + 1)); fi
}
for log in "${LOG_DIR}"/*.log; do
    player="$(basename "${log}" .log)"
    # The host is the player of side America (the joiner is China): its Command Center and dozer, and the 4 created.
    owned="$(grep -a -E '^LAN_TEST player index=[0-9]+ .* side=America ' "${log}" | tail -1 | sed -E 's/.* objects=([0-9]+) .*/\1/')"
    check "${player}: the host's player owns its 2 starting objects and the 4 created (${owned:-none})" \
        "$([[ "${owned}" == 6 ]]; echo $?)"
done
exit "${fail}"
