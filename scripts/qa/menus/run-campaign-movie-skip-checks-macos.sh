#!/usr/bin/env bash
# Copyright 2026 fnc12. GNU General Public License v3 or later.
# Esc skips a campaign mission's briefing movie (the movie of the mission's load screen, Mission IntroMovie of
# Campaign.ini), checked with the real keyboard: Esc is posted at the HID level (real-mouse/RealMouse.swift) to the
# game's window, so it goes through macOS, SDL and the game's keyboard device as a player's press does.
#
#   MENU_CHECKS_DATA=<this folder>/real-mouse ./scripts/qa/menus/run-campaign-movie-skip-checks-macos.sh <END.app> <out dir> [width height]
#
# 1. The USA campaign on Easy from the main menu without a key: the time from the Easy button to the mission's first
#    frame is the movie's length (and the map's loading).
# 2. The same with Esc 8 s after the Easy button: the mission starts at most MAX_AFTER_ESC (default 20) s after Esc and
#    at least 15 s sooner than in 1.
# Screenshots of the VM's screen: <out dir>/campaign-movie-<width>x<height>-<run>-movie.jpg (the movie, right before
# Esc in 2) and -after.jpg (2 s later). The game runs windowed at the given size (default 1920 1080) and takes the
# screen and the keyboard, so only on a machine nobody uses (the gui-sandbox VM: MENU_CHECKS=run-campaign-movie-skip-checks-macos.sh
# MENU_CHECKS_DATA=scripts/qa/menus/real-mouse run-map-dialog-checks-gui-sandbox.sh), never on someone's desktop and
# never in the CI. Needs swiftc. Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the
# number of failed checks.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

APP="${1:?usage: run-campaign-movie-skip-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-campaign-movie-skip-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
MAX_AFTER_ESC="${MAX_AFTER_ESC:-20}"
ESC_AFTER_SECONDS=8
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
MOUSE_SOURCE="${MENU_CHECKS_DATA:-${HERE}/real-mouse}/RealMouse.swift"
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${MOUSE_SOURCE}" ]] || { echo "RealMouse.swift not found: ${MOUSE_SOURCE}" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
MOUSE="${WORK}/real-mouse"
swiftc -O "${MOUSE_SOURCE}" -o "${MOUSE}" || { echo "real-mouse did not build" >&2; exit 100; }
# A 1x screen with room for the window and its title bar; the mode before comes back at the end.
read -r screen_width screen_height screen_scale <<<"$("${MOUSE}" fit "${WIDTH}" $((HEIGHT + 80)))" || exit 100
trap '"${MOUSE}" mode "${screen_width}" "${screen_height}" "${screen_scale}" >/dev/null 2>&1; rm -rf "${WORK}"' EXIT
fail=0

GAME_WINDOW_OWNER="${GAME_WINDOW_OWNER:-END}"
EASY="MainMenu.wnd:ButtonEasy"
# From the main menu into the USA campaign on Easy, then a report of the game every second: none while the load screen
# holds the game, the first one after it is the mission's first frame.
clicks="MainMenu.wnd:ButtonSinglePlayer,8;MainMenu.wnd:ButtonUSA,2;${EASY},3"
for _ in $(seq 1 150); do
    clicks+=";@game,1"
done
clicks+=";@quit,1"

expect() {  # expect <description> <actual> <expected>
    if [[ "$2" == "$3" ]]; then
        echo "PASS  $1 ($2)"
    else
        echo "FAIL  $1 (got '$2', expected '$3')"
        fail=$((fail + 1))
    fi
}

seconds_of() {  # seconds_of <log> <pattern>: the time stamp of the first line with that text
    grep -a -m 1 -- "$2" "$1" | cut -d ' ' -f 1
}

screen_shot() {  # screen_shot <name>: the VM's screen to <out dir>/campaign-movie-<size>-<name>.jpg
    screencapture -x "${WORK}/shot.png" && sips -Z 1280 -s format jpeg -s formatOptions 70 "${WORK}/shot.png" \
        --out "${OUT}/campaign-movie-${WIDTH}x${HEIGHT}-$1.jpg" >/dev/null
    rm -f "${WORK}/shot.png"
}

play() {  # play <run> <press Esc: yes|no>: the game with a fresh user data folder, its log (time-stamped) <out>/<run>.log
    local run="$1" user="${WORK}/$1" log="${OUT}/campaign-movie-${WIDTH}x${HEIGHT}-$1.log" window_x window_y window_width
    mkdir -p "${user}"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${user}/Options.ini"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        "${APP}/Contents/MacOS/run.sh" -win -noaudio -shellClicks "${clicks}" \
        > >(perl -MTime::HiRes=time -ne 'BEGIN { $| = 1; $start = time } printf "%.2f %s", time - $start, $_' > "${log}") 2>&1 &
    local game=$!
    # The time limit (the script runs alone in the VM, without scripts/ci/run-with-timeout.sh): the game and its children.
    ( sleep "${TIMEOUT_SECONDS}"; pkill -TERM -P "${game}"; kill -TERM "${game}" ) 2>/dev/null &
    local watchdog=$!
    until grep -a -q "SHELL_CLICK window=${EASY} found=yes" "${log}" 2>/dev/null; do
        kill -0 "${game}" 2>/dev/null || break
        sleep 0.1
    done
    # The game's window in front with a click on its title bar: the key goes to the window in front.
    read -r window_x window_y window_width _ <<<"$("${MOUSE}" window "${GAME_WINDOW_OWNER}")"
    [[ -n "${window_width}" ]] && "${MOUSE}" left $((window_x + window_width / 2)) $((window_y + 12))
    sleep "$((ESC_AFTER_SECONDS - 1))"
    screen_shot "${run}-movie"
    if [[ "$2" == "yes" ]]; then
        "${MOUSE}" key escape
    fi
    sleep 2
    screen_shot "${run}-after"
    # The mission's first report is all the check needs: the game ends there.
    until grep -a -q "SHELL_GAME inGame=1" "${log}"; do
        kill -0 "${game}" 2>/dev/null || break
        sleep 0.5
    done
    pkill -TERM -P "${game}" 2>/dev/null
    kill -TERM "${game}" 2>/dev/null
    wait "${game}"
    kill "${watchdog}" 2>/dev/null
    sleep 0.5  # the last lines of the log
}

# The seconds from the Easy button to the mission's first reported frame in a run's log.
mission_start_after_easy() {
    local log="${OUT}/campaign-movie-${WIDTH}x${HEIGHT}-$1.log" easy started
    easy="$(seconds_of "${log}" "SHELL_CLICK window=${EASY} found=yes")"
    started="$(seconds_of "${log}" "SHELL_GAME inGame=1")"
    [[ -n "${easy}" && -n "${started}" ]] || return 1
    perl -e 'printf "%.0f", $ARGV[1] - $ARGV[0]' "${easy}" "${started}"
}

play whole no
whole="$(mission_start_after_easy whole)" || whole=""
expect "1: the mission started after its whole movie" "$([[ -n "${whole}" ]] && echo yes || echo no)" "yes"
play esc yes
skipped="$(mission_start_after_easy esc)" || skipped=""
expect "2: the mission started after Esc" "$([[ -n "${skipped}" ]] && echo yes || echo no)" "yes"
echo "the mission's first frame after the Easy button: ${whole:-?} s with the whole movie, ${skipped:-?} s with Esc at ${ESC_AFTER_SECONDS} s"
if [[ -n "${whole}" && -n "${skipped}" ]]; then
    expect "2: the mission starts at most ${MAX_AFTER_ESC} s after Esc" \
        "$(( skipped - ESC_AFTER_SECONDS <= MAX_AFTER_ESC ? 1 : 0 ))" "1"
    expect "2: Esc makes the mission start at least 15 s sooner" "$(( whole - skipped >= 15 ? 1 : 0 ))" "1"
fi

echo "Failed checks: ${fail}"
exit "${fail}"
