#!/usr/bin/env bash
# Copyright 2026 fnc12. GNU General Public License v3 or later.
# Esc skips what a campaign mission shows before the player plays, checked with the real keyboard: Esc is posted at the
# HID level (real-mouse/RealMouse.swift) to the game's window, so it goes through macOS, SDL and the game's keyboard
# device as a player's press does.
#   - The briefing movie of the mission's load screen (Mission IntroMovie of Campaign.ini): EA's Esc, kept.
#   - The mission's cinematic, played by its scripts with the player's input off: Esc skips it to its end
#     (GameClient/CinematicSkip.h); before, Esc opened the pause menu over it.
#
#   MENU_CHECKS_DATA=<this folder>/real-mouse ./scripts/qa/menus/run-campaign-movie-skip-checks-macos.sh <END.app> <out dir> [width height]
#
# 1. The USA campaign on Easy from the main menu without a key: the time from the Easy button to the mission's first
#    frame is the movie's length (and the map's loading); the mission starts in its cinematic (the input off) and
#    CINEMATIC_SECONDS (default 12) s later it still plays.
# 2. The same with Esc 8 s after the Easy button and again 3 s into the cinematic: the mission starts at most
#    MAX_AFTER_ESC (default 20) s after the first Esc and at least 15 s sooner than in 1; the second Esc gives the input
#    back within CINEMATIC_SECONDS s and opens no pause menu.
# Screenshots of the VM's screen in <out dir>: campaign-movie-<width>x<height>-<run>-movie.jpg (the movie, right before
# the first Esc of 2), -loading.jpg (2 s later), -cinematic.jpg (right before the second Esc) and -played.jpg
# (CINEMATIC_SECONDS s later). The game runs windowed at the given size (default 1920 1080) and takes the screen and
# the keyboard, so only on a machine nobody uses (the gui-sandbox VM: MENU_CHECKS=run-campaign-movie-skip-checks-macos.sh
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
CINEMATIC_SECONDS="${CINEMATIC_SECONDS:-12}"
ESC_AFTER_SECONDS=8
ESC_INTO_CINEMATIC_SECONDS=3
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
QUIT_MENU="QuitMenu.wnd:ButtonReturn"
# From the main menu into the USA campaign on Easy, then a report of the game and of the pause menu every second: none
# while the load screen holds the game, the first one after it is the mission's first frame.
clicks="MainMenu.wnd:ButtonSinglePlayer,8;MainMenu.wnd:ButtonUSA,2;${EASY},3"
for _ in $(seq 1 150); do
    clicks+=";@game,1;@state:${QUIT_MENU},0"
done
clicks+=";@quit,1"

field() {  # field <line> <name>: a value of a SHELL_ line (quoted values without their quotes)
    sed -E -n "s/.* $2=('([^']*)'|([^ ]*)).*/\\2\\3/p" <<<"$1"
}

expect() {  # expect <description> <actual> <expected>
    if [[ "$2" == "$3" ]]; then
        echo "PASS  $1 ($2)"
    else
        echo "FAIL  $1 (got '$2', expected '$3')"
        fail=$((fail + 1))
    fi
}

log_of() {  # log_of <run>: the run's log; each line starts with its seconds since the game started
    echo "${OUT}/campaign-movie-${WIDTH}x${HEIGHT}-$1.log"
}

seconds_of() {  # seconds_of <log> <pattern>: the time stamp of the first line with that text
    grep -a -m 1 -- "$2" "$1" | cut -d ' ' -f 1
}

now() {  # the seconds since the game started, as the log's time stamps
    perl -MTime::HiRes=time -e 'printf "%.2f", time - $ARGV[0]' "${started_at}"
}

screen_shot() {  # screen_shot <name>: the VM's screen to <out dir>/campaign-movie-<size>-<name>.jpg
    screencapture -x "${WORK}/shot.png" && sips -Z 1280 -s format jpeg -s formatOptions 70 "${WORK}/shot.png" \
        --out "${OUT}/campaign-movie-${WIDTH}x${HEIGHT}-$1.jpg" >/dev/null
    rm -f "${WORK}/shot.png"
}

# play <run> <press Esc: yes|no>: the game with a fresh user data folder; with Esc, Esc on the movie and in the
# cinematic. The times of the presses: <log>.keys ("movie|cinematic <seconds>").
play() {
    local run="$1" user="${WORK}/$1" log window_x window_y window_width game watchdog
    log="$(log_of "${run}")"
    mkdir -p "${user}"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${user}/Options.ini"
    : > "${log}.keys"
    started_at="$(perl -MTime::HiRes=time -e 'printf "%.3f", time')"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        "${APP}/Contents/MacOS/run.sh" -win -noaudio -shellClicks "${clicks}" \
        > >(perl -MTime::HiRes=time -ne 'BEGIN { $| = 1; $start = shift } printf "%.2f %s", time - $start, $_' \
            "${started_at}" > "${log}") 2>&1 &
    game=$!
    # The time limit (the script runs alone in the VM, without scripts/ci/run-with-timeout.sh): the game and its children.
    ( sleep "${TIMEOUT_SECONDS}"; pkill -TERM -P "${game}"; kill -TERM "${game}" ) 2>/dev/null &
    watchdog=$!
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
        echo "movie $(now)" >> "${log}.keys"
        "${MOUSE}" key escape
    fi
    sleep 2
    screen_shot "${run}-loading"
    until grep -a -q "SHELL_GAME inGame=1" "${log}"; do
        kill -0 "${game}" 2>/dev/null || break
        sleep 0.2
    done
    sleep "${ESC_INTO_CINEMATIC_SECONDS}"
    screen_shot "${run}-cinematic"
    if [[ "$2" == "yes" ]]; then
        echo "cinematic $(now)" >> "${log}.keys"
        "${MOUSE}" key escape
    fi
    sleep "${CINEMATIC_SECONDS}"
    screen_shot "${run}-played"
    pkill -TERM -P "${game}" 2>/dev/null
    kill -TERM "${game}" 2>/dev/null
    wait "${game}"
    kill "${watchdog}" 2>/dev/null
    sleep 0.5  # the last lines of the log
}

# The seconds from the Easy button to the mission's first reported frame in a run's log.
mission_start_after_easy() {
    local log easy started
    log="$(log_of "$1")"
    easy="$(seconds_of "${log}" "SHELL_CLICK window=${EASY} found=yes")"
    started="$(seconds_of "${log}" "SHELL_GAME inGame=1")"
    [[ -n "${easy}" && -n "${started}" ]] || return 1
    perl -e 'printf "%.0f", $ARGV[1] - $ARGV[0]' "${easy}" "${started}"
}

# inputEnabled of the last mission report up to <seconds> after the run's <from> ("start": the mission's first frame,
# "cinematic": the Esc in the cinematic).
input_enabled_at() {
    local log from seconds
    log="$(log_of "$1")"
    if [[ "$2" == "start" ]]; then
        from="$(seconds_of "${log}" "SHELL_GAME inGame=1")"
    else
        from="$(sed -n "s/^$2 //p" "${log}.keys")"
    fi
    [[ -n "${from}" ]] || return 1
    seconds="$(perl -e 'print $ARGV[0] + $ARGV[1]' "${from}" "$3")"
    grep -a "SHELL_GAME inGame=1" "${log}" | UNTIL="${seconds}" perl -ne 'print if (split / /)[0] <= $ENV{UNTIL}' |
        tail -1 | { read -r line; field "${line}" inputEnabled; }
}

play whole no
whole="$(mission_start_after_easy whole)" || whole=""
expect "1: the mission started after its whole movie" "$([[ -n "${whole}" ]] && echo yes || echo no)" "yes"
expect "1: the mission starts in its cinematic (the input off)" "$(input_enabled_at whole start 0.1)" "0"
expect "1: ${CINEMATIC_SECONDS} s later the cinematic still plays" \
    "$(input_enabled_at whole start $((ESC_INTO_CINEMATIC_SECONDS + CINEMATIC_SECONDS)))" "0"

play esc yes
skipped="$(mission_start_after_easy esc)" || skipped=""
expect "2: the mission started after Esc" "$([[ -n "${skipped}" ]] && echo yes || echo no)" "yes"
echo "the mission's first frame after the Easy button: ${whole:-?} s with the whole movie, ${skipped:-?} s with Esc at ${ESC_AFTER_SECONDS} s"
if [[ -n "${whole}" && -n "${skipped}" ]]; then
    expect "2: the mission starts at most ${MAX_AFTER_ESC} s after Esc" \
        "$(( skipped - ESC_AFTER_SECONDS <= MAX_AFTER_ESC ? 1 : 0 ))" "1"
    expect "2: Esc makes the mission start at least 15 s sooner" "$(( whole - skipped >= 15 ? 1 : 0 ))" "1"
fi
expect "2: the mission starts in its cinematic (the input off)" "$(input_enabled_at esc start 0.1)" "0"
expect "2: Esc in the cinematic gives the input back within ${CINEMATIC_SECONDS} s" \
    "$(input_enabled_at esc cinematic "${CINEMATIC_SECONDS}")" "1"
menu="$(grep -a "^[0-9.]* SHELL_STATE window=${QUIT_MENU} " "$(log_of esc)" | tail -1)"
expect "2: Esc in the cinematic opens no pause menu" \
    "$([[ "$(field "${menu}" found)" == "yes" && "$(field "${menu}" hidden)" == "0" ]] && echo yes || echo no)" "no"
last="$(grep -a "SHELL_GAME inGame=1" "$(log_of esc)" | tail -1)"
echo "the skipped run's last report: frame $(field "${last}" frame), input $(field "${last}" inputEnabled)"

echo "Failed checks: ${fail}"
exit "${fail}"
