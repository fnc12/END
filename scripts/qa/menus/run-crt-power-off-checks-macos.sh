#!/usr/bin/env bash
# The old TV's switch-off that closes the game (GameClient/CrtPowerOffCurve.h, W3DDisplay::playCrtPowerOff), checked in
# the real window: the game is closed the ways a player closes it and the screen is photographed while it switches off.
#
#   ./scripts/qa/menus/run-crt-power-off-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# 1. exit: the main menu's EXIT (-shellClicks), the switch-off played slowly (-crtPowerOffMilliseconds, default 6000) and
#    photographed every half second: <out dir>/crt-exit-<n>.png.
# 2. quit: the application asked to quit as Cmd+Q asks it (an Apple Event "quit": NSApplication terminate:, SDL's quit
#    event), the same photographs: <out dir>/crt-quit-<n>.png.
# 3. fast: EXIT at the real length, filmed (screencapture -V): <out dir>/crt-exit-real-speed.mov.
# 4. off: -noCrtPowerOff closes at once.
# Each run must end by itself with exit code 0 and print "CRT_POWER_OFF played=yes picture=yes" (no for 4). The game runs
# windowed at the given size (default 1280 720): it takes the screen, so only on a machine nobody uses (the gui-sandbox
# VM: MENU_CHECKS=run-crt-power-off-checks-macos.sh run-map-dialog-checks-gui-sandbox.sh), never on someone's desktop
# and never in the CI. The screenshots need the screen recording permission of the ssh session's process. Game data:
# CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail

APP="${1:?usage: run-crt-power-off-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-crt-power-off-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1280}"
HEIGHT="${4:-720}"
SLOW_MILLISECONDS="${CRT_SLOW_MILLISECONDS:-6000}"
MENU_SECONDS="${CRT_MENU_SECONDS:-12}"  # the main menu is up and still by then
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
BUNDLE_ID="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "${APP}/Contents/Info.plist")"
fail=0
GAME_PID=""

expect() {  # expect <description> <actual> <expected>
    if [[ "$2" == "$3" ]]; then
        echo "PASS  $1 ($2)"
    else
        echo "FAIL  $1 (got '$2', expected '$3')"
        fail=$((fail + 1))
    fi
}

start() {  # start <name> [game arguments]: the game windowed with a fresh user data folder, in the background
    local name="$1"
    shift
    local user="${WORK}/${name}"
    mkdir -p "${user}"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${user}/Options.ini"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        "${APP}/Contents/MacOS/run.sh" -win -noaudio -noUpdateCheck "$@" > "${OUT}/${name}.log" 2>&1 &
    GAME_PID=$!
}

wait_for_line() {  # wait_for_line <log> <pattern> <seconds>: 0 once the log has the line
    local deadline=$((SECONDS + $3))
    while (( SECONDS < deadline )); do
        grep -a -q "$2" "$1" 2>/dev/null && return 0
        kill -0 "${GAME_PID}" 2>/dev/null || return 1
        sleep 0.2
    done
    return 1
}

photograph() {  # photograph <prefix>: the screen every half second while the game runs, at most 60 pictures
    local index=0
    while kill -0 "${GAME_PID}" 2>/dev/null && (( index < 60 )); do
        index=$((index + 1))
        screencapture -x "${OUT}/$1-$(printf '%02d' "${index}").png"
        sleep 0.5
    done
    echo "${index}"
}

EXIT_CODE=""
finish() {  # finish <seconds>: EXIT_CODE is the game's exit code once it has ended by itself, 124 when it was killed
    local deadline=$((SECONDS + $1))
    while kill -0 "${GAME_PID}" 2>/dev/null; do
        if (( SECONDS >= deadline )); then
            kill -TERM "${GAME_PID}" 2>/dev/null
            sleep 5
            kill -KILL "${GAME_PID}" 2>/dev/null
            wait "${GAME_PID}" 2>/dev/null
            EXIT_CODE=124
            return
        fi
        sleep 0.2
    done
    wait "${GAME_PID}"
    EXIT_CODE=$?
}

played() {  # played <log>: the CRT_POWER_OFF line's played and picture
    local line
    line="$(grep -a '^CRT_POWER_OFF' "$1" | tail -1)"
    sed -E -n 's/.*played=([a-z]+).*/\1/p' <<<"${line}" | tr -d '\n'
    sed -E -n 's/.*picture=([a-z]+).*/\/\1/p' <<<"${line}"
}

# 1. EXIT in the main menu, slowly.
start exit -crtPowerOffMilliseconds "${SLOW_MILLISECONDS}" -shellClicks "MainMenu.wnd:ButtonExit,${MENU_SECONDS}"
if wait_for_line "${OUT}/exit.log" '^SHELL_CLICK window=MainMenu.wnd:ButtonExit found=yes' 120; then
    echo "exit: $(photograph crt-exit) pictures"
fi
finish 30
expect "exit: the game ends by itself" "${EXIT_CODE}" "0"
expect "exit: the switch-off played over the last frame" "$(played "${OUT}/exit.log")" "yes/yes"

# 2. The application asked to quit (what Cmd+Q and the Dock's Quit do), slowly.
start quit -crtPowerOffMilliseconds "${SLOW_MILLISECONDS}" -shellClicks "@state:MainMenu.wnd:MainMenuParent,${MENU_SECONDS}"
if wait_for_line "${OUT}/quit.log" '^SHELL_STATE window=MainMenu.wnd:MainMenuParent' 120; then
    osascript -e "tell application id \"${BUNDLE_ID}\" to quit" > "${OUT}/quit-osascript.log" 2>&1 &
    echo "quit: $(photograph crt-quit) pictures"
fi
finish 30
expect "quit: the game ends by itself" "${EXIT_CODE}" "0"
expect "quit: the switch-off played over the last frame" "$(played "${OUT}/quit.log")" "yes/yes"

# 3. EXIT at the real length, filmed.
start fast -shellClicks "@state:MainMenu.wnd:MainMenuParent,${MENU_SECONDS};MainMenu.wnd:ButtonExit,2"
if wait_for_line "${OUT}/fast.log" '^SHELL_STATE window=MainMenu.wnd:MainMenuParent' 120; then
    screencapture -x -V 6 "${OUT}/crt-exit-real-speed.mov" > /dev/null 2>&1 &
fi
finish 60
expect "fast: the game ends by itself" "${EXIT_CODE}" "0"
wait
expect "fast: the switch-off played over the last frame" "$(played "${OUT}/fast.log")" "yes/yes"

# 4. Switched off.
start off -noCrtPowerOff -shellClicks "MainMenu.wnd:ButtonExit,${MENU_SECONDS}"
finish 60
expect "off: the game ends by itself" "${EXIT_CODE}" "0"
expect "off: no switch-off" "$(grep -a '^CRT_POWER_OFF' "${OUT}/off.log" | tail -1)" "CRT_POWER_OFF played=no reason=off"

echo "Failed checks: ${fail}"
exit "${fail}"
