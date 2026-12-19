#!/usr/bin/env bash
# The END bot host (Common/LanTest.h, -botRoom) against a LOCAL development END relay server, on macOS: the bot
# signs in with a stored token, hosts a bot pool room as a dedicated host (an observer nobody sees: the room is listed
# as "[BOT] vs Hard AI · 1v1 · Straight to Hormuz", its host's slot is shown nowhere), waits for a human, starts, and
# plays until one side has won. Never the production server: the bot's account comes from the development server's
# test provider (dev_sign_in.py).
#
#   ./scripts/qa/online/run-bot-host-test-macos.sh <GeneralsXZH.app> <maps folder> [name]
#
# Cases (each a fresh server database and fresh profiles; headless, -noaudio, nice 19, one game pair at a time).
# The bot is a slim headless game, as in the pool (GlobalData::isHeadlessSlim: no data only drawing uses); the human
# loads the full data as a windowed game does (-headlessFullData), so equal CRCs also show that what the slim bot
# skips does not change the simulation:
#   play       -botRoom 1v1-hard; a headless human joins (development login), gives orders (-lanTestBot) and surrenders
#              after BOT_HUMAN_FRAMES frames (-lanTestSurrender): the bot's game must end with the computer the winner,
#              the bot's refresh token must have rotated (and the new one work), the CRCs must agree; the human's lobby
#              lists the room by its title and both sides keep the host's slot out of sight (shown=no)
#   2v2        -botRoom 2v2-easy: the human lands on team 1 with a computer ally, two computers on team 2; both play
#              BOT_HUMAN_FRAMES frames (a fixed game: the ally plays on after a surrender), the CRCs agree
#   ffa        -botRoom ffa-medium: the human against three computers, no teams, on the 4-player map with the hidden
#              host as a fifth slot; both play BOT_HUMAN_FRAMES frames, the CRCs agree
#   vanish     the same, but the human's process is killed mid-game (no surrender, no goodbye): the network's player
#              timeout drops the human, the computer wins, the bot ends
#   no-token   -lanTestSignIn stored without a stored token: the bot stops at once and says how to sign in
#   ffa-leave  -botRoom ffa-medium played to its end, as in the pool: the human surrenders after BOT_LEAVE_FRAMES
#              frames and its game ends; the three computers would fight on for nobody, so the bot must end the game
#              itself ("LAN_TEST game_end reason=no_humans") and exit within BOT_LEAVE_SECONDS of the human's exit
#   1v1-leave  the same in -botRoom 1v1-hard (the computer wins at once: game_over or game_end)
#   ffa-vanish the ffa-leave game, but the human's process is killed: the disconnect manager drops the human after
#              the network's player timeout (60 s), then the bot ends the game the same way
# The maps folder holds the Hormuz map ("straight to hormuz", the bot's default; CI makes it with
# scripts/qa/maps/hormuz/build_hormuz_map.py, a development Mac has it in its user data Maps folder).
# Environment: END_SERVER_BINARY (default ~/Desktop/sources/end-server/build/end-server, the private fnc12/end-server),
# BOT_HUMAN_FRAMES (default 900), BOT_CASES (default "play vanish 2v2 ffa no-token ffa-leave 1v1-leave ffa-vanish"),
# BOT_TIMEOUT (seconds per game, 900), BOT_LEAVE_FRAMES (default 300), BOT_LEAVE_SECONDS (default 30; the vanish case
# adds the network's player timeout).
# Logs: logs/bot-host-test/<name>/<case>-{bot,human,server}.log. Exit code = failed checks.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 2 ]] || { echo "usage: $0 <GeneralsXZH.app> <maps folder> [name]" >&2; exit 100; }
APP="$(cd "$1" && pwd)" || exit 100
MAPS="$(cd "$2" && pwd)" || exit 100
NAME="${3:-bot-host}"
SERVER="${END_SERVER_BINARY:-${HOME}/Desktop/sources/end-server/build/end-server}"
[[ -x "${SERVER}" ]] || { echo "no END relay server at ${SERVER} (END_SERVER_BINARY)" >&2; exit 100; }
HUMAN_FRAMES="${BOT_HUMAN_FRAMES:-900}"
CASES="${BOT_CASES:-play vanish 2v2 ffa no-token ffa-leave 1v1-leave ffa-vanish}"
LEAVE_FRAMES="${BOT_LEAVE_FRAMES:-300}"
LEAVE_SECONDS="${BOT_LEAVE_SECONDS:-30}"
TIMEOUT="${BOT_TIMEOUT:-900}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
LOG_DIR="${PROJECT_ROOT}/logs/bot-host-test/${NAME}"
rm -rf "${LOG_DIR}" && mkdir -p "${LOG_DIR}"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/end-bot-host-XXXXXX")"
server_pid=""
game_pids=()
used_urls=()
cleanup() {
    # The games are grandchildren (nice, perl, run.sh exec END): found by their unique server address.
    for url in ${used_urls[@]+"${used_urls[@]}"}; do pkill -9 -f -- "-onlineServer ${url}" 2> /dev/null; done
    for pid in ${game_pids[@]+"${game_pids[@]}"}; do kill -9 "${pid}" 2> /dev/null; done
    [[ -n "${server_pid}" ]] && kill "${server_pid}" 2> /dev/null && wait "${server_pid}" 2> /dev/null
    rm -rf "${WORK}"
}
trap cleanup EXIT

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  ${NAME}: $1"; else echo "FAIL  ${NAME}: $1"; fail=$((fail + 1)); fi
}

# start_server <case>: a development server with an empty database on a free port; sets PORT and URL.
start_server() {
    PORT=$((18790 + RANDOM % 1000))
    URL="ws://127.0.0.1:${PORT}/relay"
    used_urls+=("${URL}")
    cat > "${WORK}/server.json" <<JSON
{
    "environment": "development",
    "public_host": "localhost",
    "listen_host": "127.0.0.1",
    "listen_port": ${PORT},
    "database_path": "${WORK}/server-$1.sqlite",
    "log_level": "info",
    "authentication": {
        "development_login": {"enabled": true, "password": ""},
        "sessions": {"requests_per_minute": 600, "request_burst": 100}
    }
}
JSON
    "${SERVER}" --config "${WORK}/server.json" > "${LOG_DIR}/$1-server.log" 2>&1 &
    server_pid=$!
    for _ in $(seq 50); do
        curl -s "http://127.0.0.1:${PORT}/status" > /dev/null && return 0
        sleep 0.2
    done
    echo "the relay server did not start (${LOG_DIR}/$1-server.log)" >&2
    exit 100
}

stop_server() {
    kill "${server_pid}" 2> /dev/null && wait "${server_pid}" 2> /dev/null
    server_pid=""
}

# start_game <log> <profile> <args...>: one headless game in the background (its own HOME), sets GAME_PID.
start_game() {
    local log="$1" profile="$2"
    shift 2
    mkdir -p "${profile}"
    (cd "${APP}/Contents/MacOS" && CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${profile}" \
        exec nice -n 19 "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT}" ./run.sh -headless -noaudio -onlineServer "${URL}" "$@") > "${log}" 2>&1 &
    GAME_PID=$!
    game_pids+=("${GAME_PID}")
}

# wait_for <log> <pattern> <seconds>: 0 once the log has the line.
wait_for() {
    for _ in $(seq $(( $3 * 2 ))); do
        grep -a -q "$2" "$1" 2> /dev/null && return 0
        sleep 0.5
    done
    return 1
}

# copy_maps <Maps folder>: the maps without the source's MapCache.ini, whose absolute paths would point the bot at
# the source folder (a map path no joiner can resolve: the joiner drops the game from its lobby).
copy_maps() {
    cp -R "${MAPS}/." "$1/"
    rm -f "$1/MapCache.ini"
}

# The room of a case, and what its title and host name are.
room_of() {
    case "$1" in
        2v2) echo 2v2-easy ;;
        ffa | ffa-leave | ffa-vanish) echo ffa-medium ;;
        *) echo 1v1-hard ;;
    esac
}

# play_case <case> <vanish 0|1|fixed|leave|leave-vanish>: fixed, both sides play BOT_HUMAN_FRAMES frames (no
# surrender, no game over); leave, the bot plays until the game is over and the human surrenders after BOT_LEAVE_FRAMES;
# leave-vanish, the same but the human's process is killed after half of them
play_case() {
    local case="$1" vanish="$2"
    local room
    room="$(room_of "${case}")"
    local human_frames="${HUMAN_FRAMES}" leaving=0 killed=0
    [[ "${vanish}" == leave* ]] && { human_frames="${LEAVE_FRAMES}"; leaving=1; }
    [[ "${vanish}" == 1 || "${vanish}" == leave-vanish ]] && killed=1
    # The 2v2 and FFA humans have the map already (as the released game has Hormuz in EndMaps.big): their lobby names
    # it. The 1v1 humans get it from the host when the game starts: until then their lobby cannot name it.
    local human_has_map=0
    [[ "${room}" == 1v1-* ]] || human_has_map=1
    local bot_args=(-botRoom "${room}" -lanTestSeed 7 -lanTestCRCInterval 100)
    [[ "${vanish}" == fixed ]] && bot_args+=(-lanTestFrames "${HUMAN_FRAMES}")
    start_server "${case}"
    local bot_data="${WORK}/${case}-bot-data"
    mkdir -p "${bot_data}/Maps"
    copy_maps "${bot_data}/Maps"
    python3 -I "${PROJECT_ROOT}/scripts/qa/online/dev_sign_in.py" store "${URL}" "TestBotAccount" "${bot_data}/EndOnlineSignIn.json" \
        > "${LOG_DIR}/${case}-sign-in.log" 2>&1
    check "${case}: the bot's test account signed in on the development server ($(tail -1 "${LOG_DIR}/${case}-sign-in.log"))" $?
    local stored_before
    stored_before="$(cat "${bot_data}/EndOnlineSignIn.json")"

    local bot_log="${LOG_DIR}/${case}-bot.log" human_log="${LOG_DIR}/${case}-human.log"
    start_game "${bot_log}" "${WORK}/${case}-bot-home" -userDataDir "${bot_data}" "${bot_args[@]}"
    local bot_pid="${GAME_PID}"
    # The human comes once the bot waits in the lobby, as a person would.
    wait_for "${bot_log}" "LAN_TEST hosting" 180
    check "${case}: the bot hosts in the lobby: $(grep -a -o "LAN_TEST hosting .*" "${bot_log}" | head -1)" $?
    local human_args=(-lanTest join -lanTestName Human -lanTestFrames "${human_frames}" -lanTestCRCInterval 100 -lanTestTimeout 300 -lanTestBot -headlessFullData)
    [[ "${vanish}" == 0 || "${vanish}" == leave ]] && human_args+=(-lanTestSurrender)
    if [[ "${human_has_map}" == 1 ]]; then
        mkdir -p "${WORK}/${case}-human-home/Library/Application Support/GeneralsX/GeneralsZH/Maps"
        copy_maps "${WORK}/${case}-human-home/Library/Application Support/GeneralsX/GeneralsZH/Maps"
    fi
    start_game "${human_log}" "${WORK}/${case}-human-home" "${human_args[@]}"
    local human_pid="${GAME_PID}"
    if [[ "${killed}" == 1 ]]; then
        # Killed in the middle of the game: no surrender, no goodbye.
        wait_for "${human_log}" "LAN_TEST crc frame=$(( human_frames / 2 / 100 * 100 ))" 600
        pkill -9 -f -- "-onlineServer ${URL} -lanTest join" 2> /dev/null
        echo "      ${case}: killed the human at $(grep -a -o "LAN_TEST crc frame=[0-9]*" "${human_log}" | tail -1)"
    fi
    local bot_code human_code
    if [[ "${leaving}" == 1 ]]; then
        # Nobody is left once the human is gone: the bot must end the game and exit soon, not play the computers'
        # war to its end (it ran for hours in the pool before 13/12/2026).
        wait "${human_pid}" 2> /dev/null
        human_code=$?
        local limit="${LEAVE_SECONDS}" waited=0
        [[ "${killed}" == 1 ]] && limit=$(( LEAVE_SECONDS + 90 ))
        while kill -0 "${bot_pid}" 2> /dev/null && [[ "${waited}" -lt "${limit}" ]]; do
            sleep 1
            waited=$((waited + 1))
        done
        local bot_ended=0
        kill -0 "${bot_pid}" 2> /dev/null && bot_ended=1
        check "${case}: the bot ended the game within ${limit} s of the human's exit (${waited} s): $(grep -a -o "LAN_TEST \(game_end\|game_over\) .*" "${bot_log}" | head -1)" \
            "$([[ "${bot_ended}" == 0 ]] && grep -a -q "LAN_TEST game_end reason=no_humans .*humans=1 " "${bot_log}" \
                || { [[ "${bot_ended}" == 0 && "${room}" == 1v1-* ]] && grep -a -q "LAN_TEST game_over .*" "${bot_log}"; }; echo $?)"
        if [[ "${bot_ended}" == 1 ]]; then
            echo "      ${case}: the bot still plays ${waited} s after the human left; stopped"
            kill -9 "${bot_pid}" 2> /dev/null
        fi
        wait "${bot_pid}"
        bot_code=$?
    else
        wait "${bot_pid}"
        bot_code=$?
        wait "${human_pid}" 2> /dev/null
        human_code=$?
    fi
    # The refresh token rotates on every use: the file holds a new one, and the new one works (on this server, whose
    # database holds the session).
    check "${case}: the bot stored the rotated refresh token" "$([[ "$(cat "${bot_data}/EndOnlineSignIn.json")" != "${stored_before}" ]]; echo $?)"
    python3 -I "${PROJECT_ROOT}/scripts/qa/online/dev_sign_in.py" refresh "${URL}" "${bot_data}/EndOnlineSignIn.json" \
        > "${LOG_DIR}/${case}-refresh.log" 2>&1
    check "${case}: the rotated token works: $(tail -1 "${LOG_DIR}/${case}-refresh.log")" $?
    stop_server

    check "${case}: the bot signed in with the stored token: $(grep -a -o "LAN_TEST sign_in account=[^ ]*" "${bot_log}" | head -1)" \
        "$(grep -a -q "LAN_TEST sign_in account=TestBotAccount store=${bot_data}" "${bot_log}"; echo $?)"
    check "${case}: the bot joined the relay as the account: $(grep -a -o "LAN_TEST online .*" "${bot_log}" | head -1)" \
        "$(grep -a -q "LAN_TEST online .*address=10\..*account=TestBotAccount" "${bot_log}"; echo $?)"
    local host_name title
    case "${room}" in
        2v2-easy) host_name="\[BOT\] 2v2 Easy AI"; title="\[BOT\] vs Easy AI · 2v2 · Straight to Hormuz" ;;
        ffa-medium) host_name="\[BOT\] FFA Medium AI"; title="\[BOT\] vs Medium AI · FFA · Straight to Hormuz" ;;
        *) host_name="\[BOT\] 1v1 Hard AI"; title="\[BOT\] vs Hard AI · 1v1 · Straight to Hormuz" ;;
    esac
    check "${case}: the bot's player name: $(grep -a -o "LAN_TEST lobby role=host name=.* local_ip" "${bot_log}" | head -1)" \
        "$(grep -a -q "LAN_TEST lobby role=host name=${host_name} local_ip" "${bot_log}"; echo $?)"
    local lobby_title="${title}"
    [[ "${human_has_map}" == 1 ]] || lobby_title="${title% · *}"
    check "${case}: the human's lobby lists the room by its title: $(grep -a -o "LAN_TEST lobby_game .*" "${human_log}" | head -1)" \
        "$(grep -a -q "LAN_TEST lobby_game listed=${lobby_title} dedicated_host=yes" "${human_log}"; echo $?)"
    check "${case}: the bot is a dedicated host, out of sight on both sides (an observer, shown=no)" \
        "$(grep -a -q "LAN_TEST slot index=0 kind=human name=${host_name} .*faction=Observer .*local=yes shown=no" "${bot_log}" \
            && grep -a -q "LAN_TEST slot index=0 kind=human name=${host_name} .*faction=Observer .*local=no shown=no" "${human_log}" \
            && grep -a -q "LAN_TEST room listed=${title} dedicated_host=yes" "${human_log}"; echo $?)"
    case "${room}" in
        2v2-easy)
            check "${case}: the human on team 1 with a computer ally, two computers on team 2" \
                "$(grep -a -q "LAN_TEST slot index=1 kind=human name=Human .*team=1 .*local=yes shown=yes" "${human_log}" \
                    && grep -a -q "LAN_TEST slot index=2 kind=computer .*team=1 " "${human_log}" \
                    && grep -a -q "LAN_TEST slot index=3 kind=computer .*team=2 " "${human_log}" \
                    && grep -a -q "LAN_TEST slot index=4 kind=computer .*team=2 " "${human_log}"; echo $?)" ;;
        ffa-medium)
            check "${case}: the human against three computers, no teams, the fifth slot open for them" \
                "$(grep -a -q "LAN_TEST hosting .*computers=3" "${bot_log}" \
                    && grep -a -q "LAN_TEST slot index=1 kind=human name=Human .*team=0 .*shown=yes" "${human_log}" \
                    && [[ "$(grep -a -c "LAN_TEST slot index=[234] kind=computer .*team=0 " "${human_log}")" == 3 ]]; echo $?)" ;;
        *)
            check "${case}: the human plays against a hard computer player" \
                "$(grep -a -q "LAN_TEST slot index=1 kind=human name=Human .*local=no" "${bot_log}" \
                    && grep -a -q "LAN_TEST hosting .*computers=1" "${bot_log}" && grep -a -q "LAN_TEST slot index=2 kind=computer" "${bot_log}"; echo $?)"
            # A human dropped by the network may leave before the computer's victory registers: then the bot ends
            # the game for nobody being left (game_end), as in the leave cases.
            check "${case}: the bot's game ended with the computer the winner: $(grep -a -o "LAN_TEST \(game_over\|game_end\) .*" "${bot_log}" | head -1)" \
                "$(grep -a "LAN_TEST game_over .*" "${bot_log}" | grep -a -q -v "winners=-\|winners=.*Human" \
                    || { [[ "${vanish}" != 0 ]] && grep -a -q "LAN_TEST game_end reason=no_humans" "${bot_log}"; }; echo $?)" ;;
    esac
    local computers=1
    [[ "${room}" == 1v1-* ]] || computers=3
    check "${case}: both sides sent the server the match's report: $(grep -a -o "LAN_TEST online_report .*" "${human_log}" | head -1)" \
        "$(grep -a -q "LAN_TEST online_report map='Straight to Hormuz' crc=[0-9A-F]* computers=${computers} sent=yes" "${bot_log}" \
            && grep -a -q "LAN_TEST online_report map='Straight to Hormuz' crc=[0-9A-F]* computers=${computers} sent=yes" "${human_log}"; echo $?)"
    check "${case}: the bot finished well (exit ${bot_code}): $(grep -a "^LAN_TEST \(ok\|error\)" "${bot_log}" | tail -1)" \
        "$([[ "${bot_code}" == 0 ]] && grep -a -q "^LAN_TEST ok .*mismatch=no" "${bot_log}"; echo $?)"
    if [[ "${killed}" == 0 ]]; then
        if [[ "${vanish}" == 0 || "${vanish}" == leave ]]; then
            check "${case}: the human surrendered after its frames (exit ${human_code}): $(grep -a -o "LAN_TEST surrender .*" "${human_log}" | head -1)" \
                "$([[ "${human_code}" == 0 ]] && grep -a -q "LAN_TEST surrender" "${human_log}"; echo $?)"
        else
            check "${case}: the human played its frames (exit ${human_code}): $(grep -a "^LAN_TEST \(ok\|error\)" "${human_log}" | tail -1)" \
                "$([[ "${human_code}" == 0 ]] && grep -a -q "^LAN_TEST ok .*mismatch=no" "${human_log}"; echo $?)"
        fi
        grep -a -o "LAN_TEST crc frame=[0-9]* crc=[0-9A-F]*" "${bot_log}" | head -$(( human_frames / 100 )) > "${WORK}/bot.crc"
        grep -a -o "LAN_TEST crc frame=[0-9]* crc=[0-9A-F]*" "${human_log}" | head -$(( human_frames / 100 )) > "${WORK}/human.crc"
        check "${case}: the bot's and the human's logic CRCs agree ($(wc -l < "${WORK}/human.crc" | tr -d ' ') compared)" \
            "$([[ -s "${WORK}/human.crc" ]] && diff -q "${WORK}/bot.crc" "${WORK}/human.crc" > /dev/null; echo $?)"
    fi
    check "${case}: the bot is a slim headless game, the human loads the full data: $(grep -a -o "LAN_TEST memory when=loaded .*" "${bot_log}" | head -1)" \
        "$(grep -a -q "LAN_TEST memory when=lobby slim=yes " "${bot_log}" && grep -a -q "LAN_TEST memory when=loaded slim=yes " "${bot_log}" \
            && grep -a -q "LAN_TEST memory when=loaded slim=no " "${human_log}"; echo $?)"
    grep -a -h "LAN_TEST \(game_over\|game_end\|network\|loaded\|memory\)" "${bot_log}" | sed "s/^/      ${case} bot: /"
}

no_token_case() {
    start_server no-token
    local bot_data="${WORK}/no-token-bot-data"
    mkdir -p "${bot_data}/Maps"
    copy_maps "${bot_data}/Maps"
    local bot_log="${LOG_DIR}/no-token-bot.log"
    start_game "${bot_log}" "${WORK}/no-token-bot-home" -userDataDir "${bot_data}" -botRoom 1v1-hard
    wait "${GAME_PID}"
    local bot_code=$?
    stop_server
    check "no-token: the bot stops without a stored sign-in (exit ${bot_code}): $(grep -a -o "LAN_TEST error: .*" "${bot_log}" | head -1)" \
        "$([[ "${bot_code}" != 0 ]] && grep -a -q "LAN_TEST error: no stored sign-in .*-lanTestSignIn telegram" "${bot_log}"; echo $?)"
    check "no-token: it never joined the relay" "$(grep -a -q "LAN_TEST online" "${bot_log}"; [[ $? != 0 ]]; echo $?)"
}

for case in ${CASES}; do
    case "${case}" in
        play) play_case play 0 ;;
        vanish) play_case vanish 1 ;;
        2v2) play_case 2v2 fixed ;;
        ffa) play_case ffa fixed ;;
        no-token) no_token_case ;;
        ffa-leave) play_case ffa-leave leave ;;
        1v1-leave) play_case 1v1-leave leave ;;
        ffa-vanish) play_case ffa-vanish leave-vanish ;;
        *) echo "unknown case ${case}" >&2; fail=$((fail + 1)) ;;
    esac
done
exit "${fail}"
