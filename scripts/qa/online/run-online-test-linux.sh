#!/usr/bin/env bash
# An online game through the END relay server between several headless game instances (Common/LanTest.h with
# -onlineServer, GameNetwork/OnlineRelay.h): the relay server runs on this machine, every instance runs in a
# Docker container of its own and reaches the server only (no LAN between them: each container is on its own
# network), joins the room of its build over the relay and plays the stock LAN game through it. The host has
# the map, the joiners receive it through the relay (the game's file transfer).
#
#   ./scripts/qa/online/run-online-test-linux.sh <END binary> <maps folder> [name]
#
# The server is the END relay (a private repository, fnc12/end-server): END_SERVER_BINARY names its built
# end-server (default /mnt/data/ci/end-server/build/end-server on casablanca; build it with
# `cmake -S . -B build && cmake --build build`). Settings (environment), besides the LAN test's LAN_MAP,
# LAN_PLAYERS, LAN_AI, LAN_SLOTS, LAN_FRAMES, LAN_SEED, LAN_CRC_INTERVAL, LAN_BOT, LAN_DOCKER_IMAGE, LAN_TIMEOUT
# LAN_WRAPPER (see scripts/qa/network/run-lan-test-linux.sh):
#   ONLINE_PORT          the server's port (default 18790 + a random part)
#   ONLINE_DELAY_MS, ONLINE_JITTER_MS, ONLINE_STALL_PERCENT, ONLINE_STALL_MS
#                        the server's test impairment: each relayed frame waits delay +- jitter, and with the
#                        stall chance a TCP-retransmission-like stall more (the end-server's
#                        src/relay/impairment_settings.h). A datagram crosses the relay once per hop, so the
#                        round trip between two players gains about 2 x delay.
#   ONLINE_MAX_RUN_AHEAD=<frames>, ONLINE_MIN_FPS=<frames per second>
#                        how the network must cope: each player's final run-ahead at most, its frame rate from the
#                        first frame to the last at least (the LAN_TEST network line)
#   ONLINE_GARBAGE=<seconds>  a stranger in the room sprays malformed lobby and game packets for that long
#                        (scripts/qa/online/online_garbage.py); the games must not notice.
# Logs: logs/online-test/<name>/<player>.log, .crc, server.log.
# Checks (PASS/FAIL, exit code = failed checks): as the LAN test, plus every instance joined the relay.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 2 ]] || { echo "usage: $0 <END binary> <maps folder> [name]" >&2; exit 100; }
GAME="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
[[ -x "${GAME}" ]] || { echo "not an executable: $1" >&2; exit 100; }
MAPS="$(cd "$2" && pwd)" || { echo "no maps folder: $2" >&2; exit 100; }
NAME="${3:-online}"
SERVER="${END_SERVER_BINARY:-/mnt/data/ci/end-server/build/end-server}"
[[ -x "${SERVER}" ]] || { echo "no END relay server at ${SERVER} (END_SERVER_BINARY)" >&2; exit 100; }
IMAGE="${LAN_DOCKER_IMAGE:-generalsx/linux-builder:latest}"
PLAYERS="${LAN_PLAYERS:-2}"
AI="${LAN_AI-medium;medium}"
FRAMES="${LAN_FRAMES:-3000}"
SEED="${LAN_SEED:-1}"
INTERVAL="${LAN_CRC_INTERVAL:-100}"
TIMEOUT="${LAN_TIMEOUT:-1800}"
PORT="${ONLINE_PORT:-$((18790 + RANDOM % 1000))}"
LOG_DIR="${PROJECT_ROOT}/logs/online-test/${NAME}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }

GAME_LIBS="$(dirname "${GAME}")"
BUILD_ROOT="$(dirname "$(dirname "${GAME}")")"
if [[ -f "${BUILD_ROOT}/CMakeCache.txt" ]]; then
    for d in "${BUILD_ROOT}" "${BUILD_ROOT}/_deps/sdl3-build" "${BUILD_ROOT}/_deps/sdl3_image-build" "${BUILD_ROOT}/_deps/dxvk-src/lib"; do
        [[ -d "${d}" ]] && GAME_LIBS="${GAME_LIBS}:${d}"
    done
fi

WORK="$(mktemp -d "${WORK_DIR:-${TMPDIR:-/tmp}}/online-test-XXXXXXXX")"
containers=()
networks=()
server_pid=""
cleanup() {
    for c in ${containers[@]+"${containers[@]}"}; do docker rm -f "${c}" > /dev/null 2>&1; done
    for n in ${networks[@]+"${networks[@]}"}; do docker network rm "${n}" > /dev/null 2>&1; done
    [[ -n "${server_pid}" ]] && kill "${server_pid}" 2> /dev/null && wait "${server_pid}" 2> /dev/null
    rm -rf "${WORK}"
}
trap cleanup EXIT
rm -rf "${LOG_DIR}" && mkdir -p "${LOG_DIR}"

# The relay server, on this machine; the containers reach it through their network's gateway.
impairment=false
[[ -n "${ONLINE_DELAY_MS:-}${ONLINE_JITTER_MS:-}${ONLINE_STALL_PERCENT:-}" ]] && impairment=true
cat > "${WORK}/server.json" <<JSON
{
    "environment": "development",
    "listen_host": "0.0.0.0",
    "listen_port": ${PORT},
    "database_path": "${WORK}/server.sqlite",
    "log_level": "info",
    "maximum_connections_per_address": 32,
    "authentication": {"development_login": {"enabled": true}},
    "impairment": {
        "enabled": ${impairment},
        "delay_milliseconds": ${ONLINE_DELAY_MS:-0},
        "jitter_milliseconds": ${ONLINE_JITTER_MS:-0},
        "stall_percent": ${ONLINE_STALL_PERCENT:-0},
        "stall_milliseconds": ${ONLINE_STALL_MS:-0},
        "seed": ${SEED}
    }
}
JSON
"${SERVER}" --config "${WORK}/server.json" > "${LOG_DIR}/server.log" 2>&1 &
server_pid=$!
for _ in $(seq 50); do
    curl -s "http://127.0.0.1:${PORT}/status" > /dev/null && break
    sleep 0.2
done
curl -s "http://127.0.0.1:${PORT}/status" > /dev/null || { echo "the relay server did not start (${LOG_DIR}/server.log)" >&2; exit 100; }

# player <index> <role> <name> <extra args...>: its own network, so the players share nothing but the server.
start_player() {
    local index="$1" role="$2" player="$3"
    shift 3
    local user="${WORK}/user${index}" cwd="${WORK}/cwd${index}"
    mkdir -p "${user}/Maps" "${cwd}/Data/Scripts"
    for loose in SkirmishScripts.scb MultiplayerScripts.scb Scripts.ini; do
        [[ -f "${ZH_DATA}/Data/Scripts/${loose}" ]] && cp "${ZH_DATA}/Data/Scripts/${loose}" "${cwd}/Data/Scripts/"
    done
    if [[ "${role}" == host ]]; then
        cp -R "${MAPS}/." "${user}/Maps/"
    fi
    local network="end-online-${NAME}-$$-${index}"
    docker network create --driver bridge "${network}" > /dev/null || exit 100
    networks+=("${network}")
    local gateway
    gateway="$(docker network inspect -f '{{range .IPAM.Config}}{{.Gateway}}{{end}}' "${network}")"
    local container="${network}-${player}"
    containers+=("${container}")
    docker run -d --name "${container}" --network "${network}" \
        --user "$(id -u):$(id -g)" --cpus 2 --memory 4g --memory-swap 4g \
        -v "${GAME_LIBS%%:*}:${GAME_LIBS%%:*}:ro" -v "${BUILD_ROOT}:${BUILD_ROOT}:ro" \
        -v "${ZH_DATA}:${ZH_DATA}:ro" -v "${GEN_DATA}:${GEN_DATA}:ro" -v "${WORK}:${WORK}" \
        -e HOME="${user}" -e GENERALSX_USER_DATA_DIR="${user}" -e CNC_GENERALS_ZH_PATH="${ZH_DATA}" -e CNC_GENERALS_PATH="${GEN_DATA}" \
        -e LD_LIBRARY_PATH="${GAME_LIBS}" -w "${cwd}" "${IMAGE}" \
        timeout -k 10 "${TIMEOUT}" ${LAN_WRAPPER:-} "${GAME}" -headless -noaudio -onlineServer "ws://${gateway}:${PORT}/relay" \
        -lanTest "${role}" -lanTestName "${player}" \
        -lanTestFrames "${FRAMES}" -lanTestCRCInterval "${INTERVAL}" -lanTestTimeout 300 \
        -lanTestCount "EndShip;EndTechShipyard;EndTech" ${LAN_BOT:+-lanTestBot} "$@" > /dev/null
}

host_args=(-lanTestMap "${LAN_MAP:-straight to hormuz.endmap}" -lanTestPlayers "${PLAYERS}" -lanTestSeed "${SEED}")
[[ -n "${AI}" ]] && host_args+=(-lanTestAI "${AI}")
[[ -n "${LAN_SLOTS:-}" ]] && host_args+=(-lanTestSlots "${LAN_SLOTS}")
start_player 0 host Host "${host_args[@]}"
for ((i = 1; i < PLAYERS; ++i)); do
    start_player "${i}" join "Player${i}"
done

garbage_pid=""
if [[ -n "${ONLINE_GARBAGE:-}" ]]; then
    # The stranger joins the players' room: the same game version (printed by the host once it joined).
    for _ in $(seq 100); do
        version="$(docker logs "${containers[0]}" 2>&1 | grep -a -o "LAN_TEST online .*version=[^ ]*" | sed -E 's/.*version=//' | head -1)"
        [[ -n "${version}" ]] && break
        sleep 0.5
    done
    python3 "${PROJECT_ROOT}/scripts/qa/online/online_garbage.py" "ws://127.0.0.1:${PORT}/relay" "${version}" "${ONLINE_GARBAGE}" "${SEED}" \
        > "${LOG_DIR}/garbage.log" 2>&1 &
    garbage_pid=$!
fi

codes=()
for c in "${containers[@]}"; do
    code="$(docker wait "${c}")"
    codes+=("${code}")
    p="${c##*-}"
    docker logs "${c}" > "${LOG_DIR}/${p}.log" 2>&1
    # timeout(1) in the container stopped the game (exit 124): the same line as scripts/ci/run-with-timeout.sh.
    [[ "${code}" == 124 ]] && echo "TIMEOUT: ${GAME} (${c}) after ${TIMEOUT} s" | tee -a "${LOG_DIR}/${p}.log" >&2
done
[[ -n "${garbage_pid}" ]] && wait "${garbage_pid}"
curl -s "http://127.0.0.1:${PORT}/status" > "${LOG_DIR}/server-status.json"

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  ${NAME}: $1"; else echo "FAIL  ${NAME}: $1"; fail=$((fail + 1)); fi
}
players=()
for c in "${containers[@]}"; do players+=("${c##*-}"); done
for i in "${!players[@]}"; do
    p="${players[$i]}"
    log="${LOG_DIR}/${p}.log"
    grep -a -o "LAN_TEST crc frame=[0-9]* crc=[0-9A-F]*" "${log}" | sed -E 's/.*frame=([0-9]+) crc=([0-9A-F]+)/\1 \2/' > "${LOG_DIR}/${p}.crc"
    check "${p} joined the relay: $(grep -a -o "LAN_TEST online .*" "${log}" | head -1)" \
        "$(grep -a -q "LAN_TEST online .*address=10\." "${log}"; echo $?)"
    check "${p} played ${FRAMES} frames (exit ${codes[$i]}): $(grep -a "^LAN_TEST \(ok\|error\)" "${log}" | tail -1)" \
        "$([[ "${codes[$i]}" == 0 ]] && grep -a -q "^LAN_TEST ok" "${log}"; echo $?)"
    check "${p}: the network saw no CRC mismatch" "$(grep -a -q "LAN_TEST mismatch" "${log}"; [[ $? != 0 ]]; echo $?)"
    if [[ "${i}" != 0 ]]; then
        check "${p} received the map through the relay: $(grep -a -o "LAN_TEST map .*" "${log}" | head -1)" \
            "$(grep -a -q "LAN_TEST map .*transferred=yes found=yes" "${log}"; echo $?)"
    fi
    network="$(grep -a -o "LAN_TEST network .*" "${log}" | tail -1)"
    run_ahead="$(sed -E 's/.*run_ahead=([0-9]+).*/\1/' <<< "${network}")"
    fps="$(sed -E 's/.*frames_per_second=([0-9.]+).*/\1/' <<< "${network}")"
    if [[ -n "${ONLINE_MAX_RUN_AHEAD:-}" ]]; then
        check "${p}: run-ahead ${run_ahead:-?} <= ${ONLINE_MAX_RUN_AHEAD} frames" \
            "$([[ -n "${run_ahead}" && "${run_ahead}" =~ ^[0-9]+$ && "${run_ahead}" -le "${ONLINE_MAX_RUN_AHEAD}" ]]; echo $?)"
    fi
    if [[ -n "${ONLINE_MIN_FPS:-}" ]]; then
        check "${p}: ${fps:-?} >= ${ONLINE_MIN_FPS} frames per second" \
            "$(awk -v f="${fps:-0}" -v m="${ONLINE_MIN_FPS}" 'BEGIN { exit !(f + 0 >= m + 0) }'; echo $?)"
    fi
    grep -a -h "LAN_TEST \(loaded\|network\)" "${log}" | sed "s/^/      ${p}: /"
done
identities="$(for p in "${players[@]}"; do grep -a -o "TEST_MAP end_map .*" "${LOG_DIR}/${p}.log" | head -1 | sed -E 's/.* (file=[^ ]*) .* (crc=[0-9A-F]* size=[0-9]*) .*/\1 \2/'; done | sort -u)"
check "every instance read the same map (${identities//$'\n'/ })" "$([[ -n "${identities}" && "$(wc -l <<< "${identities}")" == 1 ]]; echo $?)"
crc_lines="$(wc -l < "${LOG_DIR}/${players[0]}.crc")"
same=0
for p in "${players[@]:1}"; do
    diff -q "${LOG_DIR}/${players[0]}.crc" "${LOG_DIR}/${p}.crc" > /dev/null || same=1
done
check "the logic CRCs of all ${#players[@]} instances are equal (${crc_lines} compared, last: $(tail -1 "${LOG_DIR}/${players[0]}.crc"))" \
    "$([[ "${same}" == 0 && "${crc_lines}" -ge $((FRAMES / INTERVAL)) ]]; echo $?)"
[[ -n "${ONLINE_GARBAGE:-}" ]] && echo "      $(cat "${LOG_DIR}/garbage.log" | tail -1)"
echo "      server: $(cat "${LOG_DIR}/server-status.json")"
exit "${fail}"
