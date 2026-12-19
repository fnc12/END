#!/usr/bin/env bash
# A LAN game between several headless game instances on one Linux machine (Common/LanTest.h, -lanTest):
# each instance runs in its own Docker container on one private bridge network, so each has its own address
# and the stock LAN lobby finds the host by its broadcasts, as on a real LAN. The host has the map, the
# joiners start with an empty Maps folder: the map (an .endmap: one file) is transferred at the start.
#
#   ./scripts/qa/network/run-lan-test-linux.sh <END binary> <maps folder> [name]
#
# <maps folder> holds the map the host offers (e.g. <folder>/Straight to Hormuz/Straight to Hormuz.endmap,
# made by scripts/qa/maps/hormuz/build_hormuz_map.py). Settings (environment):
#   LAN_MAP      a part of the map's path in the map list (default "straight to hormuz.endmap")
#   LAN_PLAYERS  humans, the host included (default 2): one container each
#   LAN_AI       computer players, "medium;hard" (default "medium;medium")
#   LAN_SLOTS    each slot's "faction:start:team;..." (default: random factions and positions)
#   LAN_FRAMES   logic frames to play (default 3000), LAN_SEED (default 1), LAN_CRC_INTERVAL (default 100)
#   LAN_DIRECT=1 the joiners join the host by its address ("Direct Connect") instead of the broadcast lobby
#   LAN_BOT=1    every human player builds units and attacks through the network (-lanTestBot)
#   LAN_JOINERS_HAVE_MAP=1 the joiners have the map too (no transfer)
#   LAN_FULL_DATA  the players (0 = the host) that load the data only drawing uses, as a windowed game does
#                (-headlessFullData); the others are slim headless games (GlobalData::isHeadlessSlim)
#   LAN_DOCKER_IMAGE (default generalsx/linux-builder:latest: the image the game was built in)
#   LAN_TIMEOUT  seconds for the whole game (default 1800)
#   LAN_WRAPPER  a command put before the game's (e.g. "gdb -batch -ex run -ex bt --args" in an image with gdb)
# Game data: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals).
# Logs: logs/lan-test/<name>/<player>.log, <player>.crc ("frame crc" lines).
#
# Checks (PASS/FAIL lines, exit code = number of failed checks): every instance started and ran all frames
# ("LAN_TEST ok"), each was slim or loaded the full data as LAN_FULL_DATA says, the network saw no CRC mismatch, every joiner without the map received it, every instance
# read the same map (the TEST_MAP end_map identity line), and the logic CRCs every LAN_CRC_INTERVAL frames are
# the same on all instances.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 2 ]] || { echo "usage: $0 <END binary> <maps folder> [name]" >&2; exit 100; }
GAME="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
[[ -x "${GAME}" ]] || { echo "not an executable: $1" >&2; exit 100; }
MAPS="$(cd "$2" && pwd)" || { echo "no maps folder: $2" >&2; exit 100; }
NAME="${3:-lan}"
IMAGE="${LAN_DOCKER_IMAGE:-generalsx/linux-builder:latest}"
PLAYERS="${LAN_PLAYERS:-2}"
AI="${LAN_AI-medium;medium}"
FRAMES="${LAN_FRAMES:-3000}"
SEED="${LAN_SEED:-1}"
INTERVAL="${LAN_CRC_INTERVAL:-100}"
TIMEOUT="${LAN_TIMEOUT:-1800}"
LOG_DIR="${PROJECT_ROOT}/logs/lan-test/${NAME}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }

# Shared libraries of a binary straight from the build tree (see run-replay-tests-linux.sh).
GAME_LIBS="$(dirname "${GAME}")"
BUILD_ROOT="$(dirname "$(dirname "${GAME}")")"
if [[ -f "${BUILD_ROOT}/CMakeCache.txt" ]]; then
    for d in "${BUILD_ROOT}" "${BUILD_ROOT}/_deps/sdl3-build" "${BUILD_ROOT}/_deps/sdl3_image-build" "${BUILD_ROOT}/_deps/dxvk-src/lib"; do
        [[ -d "${d}" ]] && GAME_LIBS="${GAME_LIBS}:${d}"
    done
fi

WORK="$(mktemp -d "${WORK_DIR:-${TMPDIR:-/tmp}}/lan-test-XXXXXXXX")"
NETWORK="end-lan-${NAME}-$$"
containers=()
cleanup() {
    for c in ${containers[@]+"${containers[@]}"}; do docker rm -f "${c}" > /dev/null 2>&1; done
    docker network rm "${NETWORK}" > /dev/null 2>&1
    rm -rf "${WORK}"
}
trap cleanup EXIT
docker network create --driver bridge "${NETWORK}" > /dev/null || exit 100
rm -rf "${LOG_DIR}" && mkdir -p "${LOG_DIR}"

# player <index> <role> <name> <extra args...>
start_player() {
    local index="$1" role="$2" player="$3"
    shift 3
    local user="${WORK}/user${index}" cwd="${WORK}/cwd${index}"
    mkdir -p "${user}/Maps" "${cwd}/Data/Scripts"
    for loose in SkirmishScripts.scb MultiplayerScripts.scb Scripts.ini; do
        [[ -f "${ZH_DATA}/Data/Scripts/${loose}" ]] && cp "${ZH_DATA}/Data/Scripts/${loose}" "${cwd}/Data/Scripts/"
    done
    if [[ "${role}" == host || -n "${LAN_JOINERS_HAVE_MAP:-}" ]]; then
        cp -R "${MAPS}/." "${user}/Maps/"
    fi
    local data_args=()
    [[ " ${LAN_FULL_DATA:-} " == *" ${index} "* ]] && data_args+=(-headlessFullData)
    local container="${NETWORK}-${player}"
    containers+=("${container}")
    docker run -d --name "${container}" --network "${NETWORK}" \
        --user "$(id -u):$(id -g)" --cpus 2 --memory 4g --memory-swap 4g \
        -v "${GAME_LIBS%%:*}:${GAME_LIBS%%:*}:ro" -v "${BUILD_ROOT}:${BUILD_ROOT}:ro" \
        -v "${ZH_DATA}:${ZH_DATA}:ro" -v "${GEN_DATA}:${GEN_DATA}:ro" -v "${WORK}:${WORK}" \
        -e HOME="${user}" -e GENERALSX_USER_DATA_DIR="${user}" -e CNC_GENERALS_ZH_PATH="${ZH_DATA}" -e CNC_GENERALS_PATH="${GEN_DATA}" \
        -e LD_LIBRARY_PATH="${GAME_LIBS}" -w "${cwd}" "${IMAGE}" \
        timeout -k 10 "${TIMEOUT}" ${LAN_WRAPPER:-} "${GAME}" -headless -noaudio -lanTest "${role}" -lanTestName "${player}" \
        -lanTestFrames "${FRAMES}" -lanTestCRCInterval "${INTERVAL}" -lanTestTimeout 240 \
        -lanTestCount "EndShip;EndTechShipyard;EndTech" ${LAN_BOT:+-lanTestBot} ${data_args[@]+"${data_args[@]}"} "$@" > /dev/null
}

host_args=(-lanTestMap "${LAN_MAP:-straight to hormuz.endmap}" -lanTestPlayers "${PLAYERS}" -lanTestSeed "${SEED}")
[[ -n "${AI}" ]] && host_args+=(-lanTestAI "${AI}")
[[ -n "${LAN_SLOTS:-}" ]] && host_args+=(-lanTestSlots "${LAN_SLOTS}")
start_player 0 host Host "${host_args[@]}"
HOST_IP="$(docker inspect -f '{{range .NetworkSettings.Networks}}{{.IPAddress}}{{end}}' "${containers[0]}")"
for ((i = 1; i < PLAYERS; ++i)); do
    join_args=()
    [[ -n "${LAN_DIRECT:-}" ]] && join_args+=(-lanTestJoinIP "${HOST_IP}")
    start_player "${i}" join "Player${i}" ${join_args[@]+"${join_args[@]}"}
done

# Wait for every container, then keep its log.
codes=()
for c in "${containers[@]}"; do
    code="$(docker wait "${c}")"
    codes+=("${code}")
    docker logs "${c}" > "${LOG_DIR}/${c#${NETWORK}-}.log" 2>&1
    # timeout(1) in the container stopped the game (exit 124): the same line as scripts/ci/run-with-timeout.sh.
    [[ "${code}" == 124 ]] && echo "TIMEOUT: ${GAME} (${c}) after ${TIMEOUT} s" | tee -a "${LOG_DIR}/${c#${NETWORK}-}.log" >&2
done

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  ${NAME}: $1"; else echo "FAIL  ${NAME}: $1"; fail=$((fail + 1)); fi
}
players=()
for c in "${containers[@]}"; do players+=("${c#${NETWORK}-}"); done
for i in "${!players[@]}"; do
    p="${players[$i]}"
    log="${LOG_DIR}/${p}.log"
    grep -a -o "LAN_TEST crc frame=[0-9]* crc=[0-9A-F]*" "${log}" | sed -E 's/.*frame=([0-9]+) crc=([0-9A-F]+)/\1 \2/' > "${LOG_DIR}/${p}.crc"
    check "${p} played ${FRAMES} frames (exit ${codes[$i]}): $(grep -a "^LAN_TEST \(ok\|error\)" "${log}" | tail -1)" \
        "$([[ "${codes[$i]}" == 0 ]] && grep -a -q "^LAN_TEST ok" "${log}"; echo $?)"
    check "${p}: the network saw no CRC mismatch" "$(grep -a -q "LAN_TEST mismatch" "${log}"; [[ $? != 0 ]]; echo $?)"
    slim=yes
    [[ " ${LAN_FULL_DATA:-} " == *" ${i} "* ]] && slim=no
    check "${p}: slim=${slim}: $(grep -a -o "LAN_TEST memory when=end .*" "${log}" | head -1)" \
        "$(grep -a -q "LAN_TEST memory when=end slim=${slim} " "${log}"; echo $?)"
    if [[ "${i}" != 0 && -z "${LAN_JOINERS_HAVE_MAP:-}" ]]; then
        check "${p} received the map: $(grep -a -o "LAN_TEST map .*" "${log}" | head -1)" \
            "$(grep -a -q "LAN_TEST map .*transferred=yes found=yes" "${log}"; echo $?)"
    fi
done
# The same map on every instance: the kind, the END identity (crc, size) of the TEST_MAP end_map line.
identities="$(for p in "${players[@]}"; do grep -a -o "TEST_MAP end_map .*" "${LOG_DIR}/${p}.log" | head -1 | sed -E 's/.* (file=[^ ]*) .* (crc=[0-9A-F]* size=[0-9]*) .*/\1 \2/'; done | sort -u)"
check "every instance read the same map (${identities//$'\n'/ })" "$([[ -n "${identities}" && "$(wc -l <<< "${identities}")" == 1 ]]; echo $?)"
crc_lines="$(wc -l < "${LOG_DIR}/${players[0]}.crc")"
same=0
for p in "${players[@]:1}"; do
    diff -q "${LOG_DIR}/${players[0]}.crc" "${LOG_DIR}/${p}.crc" > /dev/null || same=1
done
check "the logic CRCs of all ${#players[@]} instances are equal (${crc_lines} compared, last: $(tail -1 "${LOG_DIR}/${players[0]}.crc"))" \
    "$([[ "${same}" == 0 && "${crc_lines}" -ge $((FRAMES / INTERVAL)) ]]; echo $?)"
grep -a -h "LAN_TEST \(count\|player\)" "${LOG_DIR}/${players[0]}.log" | sed 's/^/      /'
exit "${fail}"
