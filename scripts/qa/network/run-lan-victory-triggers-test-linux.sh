#!/usr/bin/env bash
# The LAN game test of victory by the map's triggers (Linux, CI; END-CORRIDORS C6): the trigger action player.defeat
# defeats a player on every instance of a LAN game in the same frame, and the game ends there for the last alliance,
# in sync. The map is Tournament Desert with the trigger set of the headless test
# (scripts/qa/maps/victory-triggers/victory-triggers.etg: at 5 s player.defeat(player(2))) and the map rule
# victory = triggers (scripts/qa/maps/victory-triggers/rules-lan.json, no slot rules). run-lan-test-linux.sh plays it
# between two headless game instances in Docker containers (the joiner gets the map from the host) and compares their
# logic CRCs. Checked here too: on every instance the game is over at frame 150 with the host the winner
# ("LAN_TEST game_over"), and the joiner's player (side China) owns nothing at the end (killed at its defeat).
#
#   ./scripts/qa/network/run-lan-victory-triggers-test-linux.sh <END binary> <end-editor-cli>
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH, LAN_DOCKER_IMAGE (default generalsx/linux-builder:latest; the
# map is made in it too), LAN_FRAMES (default 450). Logs: logs/lan-test/victory-triggers/.
# Exit code: number of failed checks.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 2 ]] || { echo "usage: $0 <END binary> <end-editor-cli>" >&2; exit 100; }
GAME="$1"
CLI="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"
IMAGE="${LAN_DOCKER_IMAGE:-generalsx/linux-builder:latest}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
MAPS="${PROJECT_ROOT}/build/lan-victory-triggers-maps"
NAME=victory-triggers
LOG_DIR="${PROJECT_ROOT}/logs/lan-test/${NAME}"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/victory-triggers"
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
RULES_TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_slot_rules.py"
rm -rf "${MAPS}" && mkdir -p "${MAPS}/VictoryTriggersLan" "${PROJECT_ROOT}/logs/lan-test"

build_log="${PROJECT_ROOT}/logs/lan-test/build-victory-triggers-map.log"
docker run --rm --user "$(id -u):$(id -g)" --memory 8g --memory-swap 8g --cpus 4 -e HOME=/tmp -v "${PROJECT_ROOT}:${PROJECT_ROOT}" -v "${ZH_DATA}:${ZH_DATA}:ro" \
    -w "${PROJECT_ROOT}" "${IMAGE}" bash -c '
        set -e
        python3 -I "$1" --extract "$2/MapsZH.big" "Maps\\Tournament Desert\\Tournament Desert.map" "$4/stock.map"
        "$5" --end-map "$4/stock.map" "$3/victory-triggers.etg" "$4/triggers.endmap"
        python3 -I "$6" "$4/triggers.endmap" "$4/VictoryTriggersLan/VictoryTriggersLan.endmap" "$3/rules-lan.json"
        rm -f "$4/stock.map" "$4/triggers.endmap"
    ' build-map "${TOOL}" "${ZH_DATA}" "${TEST_DIR}" "${MAPS}" "${CLI}" "${RULES_TOOL}" > "${build_log}" 2>&1
if ! ls "${MAPS}"/VictoryTriggersLan/VictoryTriggersLan.endmap > /dev/null 2>&1; then
    echo "FAIL  the victory-triggers LAN map was not made (${build_log})"
    tail -20 "${build_log}"
    exit 1
fi

env LAN_MAP="victorytriggerslan.endmap" LAN_PLAYERS=2 LAN_AI= "LAN_SLOTS=FactionAmerica:1:1;FactionChina:2:2" \
    LAN_FRAMES="${LAN_FRAMES:-450}" "${PROJECT_ROOT}/scripts/qa/network/run-lan-test-linux.sh" "${GAME}" "${MAPS}" "${NAME}"
fail=$?

check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  ${NAME}: $1"; else echo "FAIL  ${NAME}: $1"; fail=$((fail + 1)); fi
}
for log in "${LOG_DIR}"/*.log; do
    player="$(basename "${log}" .log)"
    over="$(grep -a -E -m1 '^LAN_TEST game_over ' "${log}")"
    check "${player}: the game is over at frame 150, the host the winner (${over:-no game_over line})" \
        "$([[ "${over}" =~ end_frame=150\ winners=Host$ ]]; echo $?)"
    # The joiner is the player of side China: killed at its defeat, it owns nothing.
    owned="$(grep -a -E '^LAN_TEST player index=[0-9]+ .* side=China ' "${log}" | tail -1 | sed -E 's/.* objects=([0-9]+) .*/\1/')"
    check "${player}: the joiner's player owns nothing after its defeat (${owned:-none})" "$([[ "${owned}" == 0 ]]; echo $?)"
done
exit "${fail}"
