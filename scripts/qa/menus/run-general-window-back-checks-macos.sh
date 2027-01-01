#!/usr/bin/env bash
# Copyright 2026 fnc12. GNU General Public License v3 or later.
# The Back side button of the mouse on the General's Powers window in a match (GameClient/MouseSideButtons.h), checked
# with the real mouse: the clicks and the side button presses are posted at the HID level (real-mouse/RealMouse.swift)
# in the game's window, so they go through macOS, SDL, the game's mouse device and its window manager as a player's do.
# The game reports the window's state ("@state" lines) and takes a screenshot before and after every press.
#
#   MENU_CHECKS_DATA=<this folder>/real-mouse ./scripts/qa/menus/run-general-window-back-checks-macos.sh <END.app> <out dir> [width height]
#
# In a skirmish match:
# 1. a left click on the control bar's general's star opens the General's Powers window;
# 2. Back (macOS's other button 3, SDL's X1) closes it, as its own close button does, and opens no in-game menu;
# 3. the star opens it again, 4. Back closes it again;
# 5. Back with the window closed (over the star) does nothing: no in-game menu, the match goes on.
# Screenshots: <out dir>/general-window-back-<width>x<height>-<step>-before.jpg and -after.jpg. The game runs windowed
# at the given size (default 1920 1080) and takes the screen and the mouse, so only on a machine nobody uses (the
# gui-sandbox VM: MENU_CHECKS=run-general-window-back-checks-macos.sh MENU_CHECKS_DATA=scripts/qa/menus/real-mouse
# run-map-dialog-checks-gui-sandbox.sh), never on someone's desktop and never in the CI. The main screen is switched
# to a 1x mode that holds the window, if it is not one, and switched back at the end. Needs swiftc. Game data:
# CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

APP="${1:?usage: run-general-window-back-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-general-window-back-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-240}"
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
GENERALS_POWERS="GeneralsExpPoints.wnd:GenExpParent"
GENERAL_STAR="ControlBar.wnd:ButtonGeneral"
QUIT_MENU="QuitMenu.wnd:ButtonReturn"
SCREEN="SkirmishGameOptionsMenu.wnd"
# From the main menu into a skirmish match.
START_MATCH="MainMenu.wnd:ButtonSinglePlayer,6;MainMenu.wnd:ButtonSkirmish,2;${SCREEN}:ButtonStart,4;@game,40"
# The presses, in order: "<left|back> <window the press is on>".
STEPS=(
    "left ${GENERAL_STAR}"
    "back ${GENERALS_POWERS}"
    "left ${GENERAL_STAR}"
    "back ${GENERALS_POWERS}"
    "back ${GENERAL_STAR}"
)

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

shown() {  # shown <line>: "yes" when the window exists and is not hidden
    if [[ "$(field "$1" found)" == "yes" && "$(field "$1" hidden)" == "0" ]]; then echo yes; else echo no; fi
}

# The game's screenshots (sshot_<time>.png; on macOS "Screenshots\" is a part of the file's name) go to <out dir> as
# JPEG as soon as they are written: the VM's disk has little room.
keep_screenshots() {
    local file step which
    while IFS= read -r file; do
        step=$((shots / 2 + 1))
        which=after
        (( shots % 2 == 0 )) && which=before
        sips -s format jpeg -s formatOptions 85 "${file}" \
            --out "${OUT}/general-window-back-${WIDTH}x${HEIGHT}-$(printf '%02d' "${step}")-${which}.jpg" >/dev/null
        rm -f "${file}"
        shots=$((shots + 1))
    done < <(find "${user}" -name '*sshot_*.png' -size +0 | sort)
}

wait_for_screenshots() {  # wait_for_screenshots <count>: until the game has taken that many (false when it has ended)
    while (( $(grep -a -c '^SHELL_SCREENSHOT' "${log}") < $1 )); do
        kill -0 "${game}" 2>/dev/null || return 1
        sleep 0.1
    done
    sleep 0.3  # the file is written by then
    keep_screenshots
}

press() {  # press <left|back> <window>: the real mouse on the middle of that window, at its place in the game's window
    local before x y width height window_x window_y window_width window_height point_x point_y
    before="$(grep -a "^SHELL_STATE window=$2 " "${log}" | tail -1)"
    x="$(field "${before}" x)"
    y="$(field "${before}" y)"
    width="$(field "${before}" width)"
    height="$(field "${before}" height)"
    if [[ -z "${x}" || "$(field "${before}" found)" != "yes" ]]; then
        echo "FAIL  $2 is not on the screen"
        fail=$((fail + 1))
        return 1
    fi
    read -r window_x window_y window_width window_height <<<"$("${MOUSE}" window "${GAME_WINDOW_OWNER}")"
    if [[ "${window_width}" != "${WIDTH}" ]]; then
        echo "FAIL  the game's window is '${window_width}' points wide, not ${WIDTH}: the presses would miss"
        fail=$((fail + 1))
        return 1
    fi
    # The window's content is the game's picture 1:1 under the title bar.
    point_x=$((window_x + x + width / 2))
    point_y=$((window_y + window_height - HEIGHT + y + height / 2))
    echo "PRESS $1 $2 game=$((x + width / 2)),$((y + height / 2)) screen=${point_x},${point_y}" >> "${log}.presses"
    "${MOUSE}" "$1" "${point_x}" "${point_y}"
}

state() {  # state <window> <n>: the n-th SHELL_STATE line of that window
    grep -a "^SHELL_STATE window=$1 " "${log}" | sed -n "$2p"
}

# Per step the game reports the windows' state and takes a screenshot before the press (the script presses once that
# screenshot is taken), then their state and a screenshot after it.
clicks="${START_MATCH};@display,1"
for step in "${STEPS[@]}"; do
    clicks+=";@state:${GENERAL_STAR},3;@state:${GENERALS_POWERS},0;@state:${QUIT_MENU},0;@screenshot,0.2"
    clicks+=";@state:${GENERAL_STAR},3;@state:${GENERALS_POWERS},0;@state:${QUIT_MENU},0;@screenshot,0.2"
done
clicks+=";@game,0;@quit,2"
log="${OUT}/general-window-back-${WIDTH}x${HEIGHT}.log"
user="${WORK}/user"
mkdir -p "${user}"
printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${user}/Options.ini"
rm -f "${log}.presses"
CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
    "${APP}/Contents/MacOS/run.sh" -win -noaudio -shellClicks "${clicks}" > "${log}" 2>&1 &
game=$!
# The time limit (the script runs alone in the VM, without scripts/ci/run-with-timeout.sh): the game and its children.
( sleep "${TIMEOUT_SECONDS}"; pkill -TERM -P "${game}"; kill -TERM "${game}" ) 2>/dev/null &
watchdog=$!
shots=0
index=0
for step in "${STEPS[@]}"; do
    read -r button window <<<"${step}"
    if ! wait_for_screenshots $((index * 2 + 1)); then
        echo "FAIL  the game ended before step $((index + 1))"
        fail=$((fail + 1))
        break
    fi
    if (( index == 0 )); then
        # The game's window in front with a click on its title bar: a click on a window behind only brings it there.
        read -r window_x window_y window_width _ <<<"$("${MOUSE}" window "${GAME_WINDOW_OWNER}")"
        [[ -n "${window_width}" ]] && "${MOUSE}" left $((window_x + window_width / 2)) $((window_y + 12))
        sleep 0.5
    fi
    press "${button}" "${window}" || break
    index=$((index + 1))
done
wait "${game}"
kill "${watchdog}" 2>/dev/null
keep_screenshots
echo "presses: $(cat "${log}.presses" 2>/dev/null | wc -l | tr -d ' ') of ${#STEPS[@]}"

display="$(grep -a '^SHELL_DISPLAY' "${log}" | head -1)"
expect "the game runs at ${WIDTH}x${HEIGHT}" "$(field "${display}" width)x$(field "${display}" height)" "${WIDTH}x${HEIGHT}"
games="$(grep -a '^SHELL_GAME' "${log}")"
expect "the match started" "$(field "$(sed -n 1p <<<"${games}")" inGame)" "1"
# The states of a window: two per step, before and after its press.
expect "step 1: the General's Powers window starts closed" "$(shown "$(state "${GENERALS_POWERS}" 1)")" "no"
expect "step 1: the star opens it" "$(shown "$(state "${GENERALS_POWERS}" 2)")" "yes"
expect "step 2: Back closes it" "$(shown "$(state "${GENERALS_POWERS}" 4)")" "no"
expect "step 2: Back opens no in-game menu" "$(shown "$(state "${QUIT_MENU}" 4)")" "no"
expect "step 3: the star opens it again" "$(shown "$(state "${GENERALS_POWERS}" 6)")" "yes"
expect "step 4: Back closes it again" "$(shown "$(state "${GENERALS_POWERS}" 8)")" "no"
expect "step 4: Back opens no in-game menu" "$(shown "$(state "${QUIT_MENU}" 8)")" "no"
expect "step 5: Back with nothing open leaves the window closed" "$(shown "$(state "${GENERALS_POWERS}" 10)")" "no"
expect "step 5: and opens no in-game menu" "$(shown "$(state "${QUIT_MENU}" 10)")" "no"
expect "the match goes on" "$(field "$(sed -n 2p <<<"${games}")" inGame)" "1"

echo "Failed checks: ${fail}"
exit "${fail}"
