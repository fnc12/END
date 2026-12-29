#!/usr/bin/env bash
# Copyright 2026 fnc12. GNU General Public License v3 or later.
# Right clicks on the slot lists of the skirmish and LAN game setup (GameClient/ComboBoxNextEntry.h,
# GameNetwork/LobbySlotComboBoxes.h) and the width of the lists' drop down arrows (GameClient/ComboBoxDropDownButtonSize.h),
# checked with the real mouse:
# the clicks are posted at the HID level (real-mouse/RealMouse.swift) at the lists' places in the game's window, so
# they go through macOS, SDL, the game's mouse device and its window manager as a player's do. The game reports each
# list's state ("@state" lines) and takes a screenshot before and after every click.
#
#   MENU_CHECKS_DATA=<this folder>/real-mouse ./scripts/qa/menus/run-lobby-right-click-checks-macos.sh <END.app> <out dir> [width height]
#
# 1. A computer's list: right clicks go Easy, Medium, Hard and back to Easy (never to Open), on the list's text and
#    on its arrow; the list never opens.
# 2. An open slot's list: Open, Closed, Open.
# 3. The faction, team and color lists: the entry after the selected one. A color another slot has is not in the list,
#    so the next color of the local player's list is not the computer's.
# 4. The starting money's list (no slot's) does not change on a right click; a left click still opens a slot's list.
# 5. The drop down arrows keep the shape they have at 800x600: 21 pixels times the smaller of the layout's scales.
# 6. The LAN game setup, hosted alone: the same right clicks, with the host's checks (a computer set by the left list
#    first, then Medium, Hard, Easy; an open slot Closed or a closed one Open; the host's own faction and color).
# Screenshots: <out dir>/lobby-right-click-<skirmish|lan>-<width>x<height>-<step>-before.jpg and -after.jpg. The game runs windowed
# at the given size (default 1920 1080) and takes the screen and the mouse, so only on a machine nobody uses (the
# gui-sandbox VM: MENU_CHECKS=run-lobby-right-click-checks-macos.sh MENU_CHECKS_DATA=scripts/qa/menus/real-mouse
# run-map-dialog-checks-gui-sandbox.sh), never on someone's desktop and never in the CI. The main screen is switched
# to a 1x mode that holds the window, if it is not one, and switched back at the end. Needs swiftc. Game data:
# CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

APP="${1:?usage: run-lobby-right-click-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-lobby-right-click-checks-macos.sh <app> <out dir> [width height]}"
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

# play <scenario> <screen> <clicks to the screen>: the game windowed with a fresh user data folder, the steps of STEPS
# ("<button> <list> <where>": a right or left click on the list's text or on its arrow) clicked with the real mouse.
# Per step the game reports the list's state and takes a screenshot before the click (the script clicks once that
# screenshot is taken), then its state and a screenshot after it. Its log is <out>/lobby-right-click-<scenario>-<size>.log.
play() {
    SCENARIO="$1"
    SCREEN="$2"
    local clicks="$3;@display,4" step list button where index=0
    for step in "${STEPS[@]}"; do
        read -r _ list _ <<<"${step}"
        clicks+=";@state:${SCREEN}:${list},3;@screenshot,0.2;@state:${SCREEN}:${list},3;@screenshot,0.2"
    done
    clicks+=";@quit,2"
    log="${OUT}/lobby-right-click-${SCENARIO}-${WIDTH}x${HEIGHT}.log"
    user="${WORK}/user-${SCENARIO}"
    mkdir -p "${user}"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${user}/Options.ini"
    rm -f "${log}.clicks"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        "${APP}/Contents/MacOS/run.sh" -win -noaudio -shellClicks "${clicks}" > "${log}" 2>&1 &
    game=$!
    # The time limit (the script runs alone in the VM, without scripts/ci/run-with-timeout.sh): the game and its children.
    ( sleep "${TIMEOUT_SECONDS}"; pkill -TERM -P "${game}"; kill -TERM "${game}" ) 2>/dev/null &
    local watchdog=$!
    shots=0
    # The game's window in front with a click on its title bar: a left click on a window behind only brings it there.
    if wait_for_screenshots 1; then
        local window_x window_y window_width
        read -r window_x window_y window_width _ <<<"$("${MOUSE}" window "${GAME_WINDOW_OWNER}")"
        [[ -n "${window_width}" ]] && "${MOUSE}" left $((window_x + window_width / 2)) $((window_y + 12))
        sleep 0.5
    fi
    for step in "${STEPS[@]}"; do
        read -r button list where <<<"${step}"
        if ! wait_for_screenshots $((index * 2 + 1)); then
            echo "FAIL  ${SCENARIO}: the game ended before step $((index + 1))"
            fail=$((fail + 1))
            break
        fi
        click "${button}" "${list}" "${where}" || break
        index=$((index + 1))
    done
    wait "${game}"
    kill "${watchdog}" 2>/dev/null
    keep_screenshots
    echo "${SCENARIO}: clicks $(cat "${log}.clicks" 2>/dev/null | wc -l | tr -d ' ') of ${#STEPS[@]}"
    local display
    display="$(grep -a '^SHELL_DISPLAY' "${log}" | head -1)"
    expect "${SCENARIO}: the game runs at ${WIDTH}x${HEIGHT}" "$(field "${display}" width)x$(field "${display}" height)" "${WIDTH}x${HEIGHT}"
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
            --out "${OUT}/lobby-right-click-${SCENARIO}-${WIDTH}x${HEIGHT}-$(printf '%02d' "${step}")-${which}.jpg" >/dev/null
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

click() {  # click <left|right> <list> <text|arrow>: the real mouse on the list, at its place in the game's window
    local before x y width height window_x window_y window_width window_height point_x screen_x screen_y
    before="$(grep -a "^SHELL_STATE window=${SCREEN}:$2 " "${log}" | tail -1)"
    x="$(field "${before}" x)"
    y="$(field "${before}" y)"
    width="$(field "${before}" width)"
    height="$(field "${before}" height)"
    if [[ -z "${x}" || "$(field "${before}" found)" != "yes" ]]; then
        echo "FAIL  ${SCENARIO}: $2 is not on the screen"
        fail=$((fail + 1))
        return 1
    fi
    read -r window_x window_y window_width window_height <<<"$("${MOUSE}" window "${GAME_WINDOW_OWNER}")"
    if [[ "${window_width}" != "${WIDTH}" ]]; then
        echo "FAIL  ${SCENARIO}: the game's window is '${window_width}' points wide, not ${WIDTH}: the clicks would miss"
        fail=$((fail + 1))
        return 1
    fi
    if [[ "$3" == "arrow" ]]; then
        point_x=$((x + width - 6))
    else
        point_x=$((x + width / 3))
    fi
    # The window's content is the game's picture 1:1 under the title bar.
    screen_x=$((window_x + point_x))
    screen_y=$((window_y + window_height - HEIGHT + y + height / 2))
    echo "CLICK $1 $2 $3 game=${point_x},$((y + height / 2)) screen=${screen_x},${screen_y}" >> "${log}.clicks"
    "${MOUSE}" "$1" "${screen_x}" "${screen_y}"
}

state() {  # state <list> <n>: the n-th SHELL_STATE line of that list in the scenario's log
    grep -a "^SHELL_STATE window=${SCREEN}:$1 " "${log}" | sed -n "$2p"
}

# step_state <step from 1> before|after: the state of that step's list around its click.
step_state() {
    local step="$1" which="$2" list number=0 index=0
    read -r _ list _ <<<"${STEPS[$((step - 1))]}"
    # How many states of that list came before: two per earlier step of the same list.
    for ((index = 0; index < step - 1; ++index)); do
        if [[ "${STEPS[${index}]}" == *" ${list} "* ]]; then
            number=$((number + 2))
        fi
    done
    if [[ "${which}" == "before" ]]; then
        number=$((number + 1))
    else
        number=$((number + 2))
    fi
    state "${list}" "${number}"
}

item() {  # item <state line> <index from 0>: an entry of the list's items
    field "$1" items | tr '|' '\n' | sed -n "$(($2 + 1))p"
}

text_before() {
    field "$(step_state "$1" before)" text
}

text_after() {
    field "$(step_state "$1" after)" text
}

expect_closed() {  # expect_closed <step>...: the lists stayed closed after these steps
    local step
    for step in "$@"; do
        expect "${SCENARIO} step ${step}: the list did not open" "$(field "$(step_state "${step}" after)" open)" "0"
    done
}

expect_next_entry() {  # expect_next_entry <step>...: the list went from its first entry to its second
    local step before
    for step in "$@"; do
        before="$(step_state "${step}" before)"
        expect "${SCENARIO} step ${step} ($(field "${before}" window)): starts on its first entry" "$(field "${before}" text)" "$(item "${before}" 0)"
        expect "${SCENARIO} step ${step}: the next entry" "$(text_after "${step}")" "$(item "${before}" 1)"
    done
}

# Skirmish: an easy computer in slot 1 and open slots after it, as a new skirmish starts.
STEPS=(
    "right ComboBoxPlayer1 text"
    "right ComboBoxPlayer1 arrow"
    "right ComboBoxPlayer1 text"
    "right ComboBoxPlayer2 text"
    "right ComboBoxPlayer2 arrow"
    "right ComboBoxPlayerTemplate1 text"
    "right ComboBoxTeam1 text"
    "right ComboBoxColor1 text"
    "right ComboBoxColor0 text"
    "right ComboBoxStartingCash text"
    "left ComboBoxPlayer1 text"
)
play skirmish "SkirmishGameOptionsMenu.wnd" "MainMenu.wnd:ButtonSinglePlayer,6;MainMenu.wnd:ButtonSkirmish,2"

# 1. The computer in slot 1: Easy, Medium, Hard, Easy.
expect "skirmish: slot 1 starts as an easy computer" "$(text_before 1)" "Easy Army"
expect "skirmish: right click on its text: Medium" "$(text_after 1)" "Medium Army"
expect "skirmish: right click on its arrow: Hard" "$(text_after 2)" "Hard Army"
expect "skirmish: right click after Hard: Easy again, not Open" "$(text_after 3)" "Easy Army"
# 2. The open slot 2: Closed, Open.
expect "skirmish: slot 2 starts open" "$(text_before 4)" "Open"
expect "skirmish: right click: Closed" "$(text_after 4)" "Closed"
expect "skirmish: right click on its arrow: Open again" "$(text_after 5)" "Open"
# 3. Faction, team, color: the entry after the selected one.
expect_next_entry 6 7 8 9
computer_color="$(text_after 8)"
local_colors="$(field "$(step_state 9 before)" items)"
expect "skirmish: the computer's color (${computer_color}) is not in the local player's list" \
    "$([[ "|${local_colors}|" == *"|${computer_color}|"* ]] && echo listed || echo missing)" "missing"
expect_closed 1 2 3 4 5 6 7 8 9
# 4. Not a slot's list: the starting money stays; the left button still opens a list.
expect "skirmish: a right click on the starting money changes nothing" "$(text_after 10)" "$(text_before 10)"
expect "skirmish: a left click still opens slot 1's list" "$(field "$(step_state 11 after)" open)" "1"
expect "skirmish: and changes nothing" "$(text_after 11)" "$(text_before 11)"

# 5. The arrows: 21 pixels at 800x600, scaled with the layout (its width is the screen's up to 16:9).
layout_width="${WIDTH}"
if (( WIDTH * 9 > HEIGHT * 16 )); then
    layout_width=$(( (HEIGHT * 16 + 4) / 9 ))
fi
expected_arrow="$(awk -v w="${layout_width}" -v h="${HEIGHT}" 'BEGIN { s = w / 800; if (h / 600 < s) s = h / 600; printf "%d", 21 * s + 0.5 }')"
for list in ComboBoxPlayer1 ComboBoxColor1 ComboBoxPlayerTemplate1 ComboBoxTeam1; do
    drop_down="$(field "$(state "${list}" 1)" dropDown)"
    expect "skirmish: ${list}'s arrow is ${expected_arrow} pixels wide" "${drop_down%x*}" "${expected_arrow}"
done

# 6. LAN, hosted alone: slot 1 made an easy computer with the left list first (a selection as a click in it), slot 2 open.
LAN="LanGameOptionsMenu.wnd"
STEPS=(
    "right ComboBoxPlayer1 text"
    "right ComboBoxPlayer1 arrow"
    "right ComboBoxPlayer1 text"
    "right ComboBoxPlayer2 text"
    "right ComboBoxPlayerTemplate0 text"
    "right ComboBoxColor0 text"
)
play lan "${LAN}" "MainMenu.wnd:ButtonMultiplayer,6;MainMenu.wnd:ButtonNetwork,2;LanLobbyMenu.wnd:ButtonHost,4;${LAN}:ComboBoxPlayer1=Easy Army,3"
expect "lan: slot 1 is an easy computer" "$(text_before 1)" "Easy Army"
expect "lan: right click: Medium" "$(text_after 1)" "Medium Army"
expect "lan: right click on its arrow: Hard" "$(text_after 2)" "Hard Army"
expect "lan: right click after Hard: Easy again" "$(text_after 3)" "Easy Army"
# Slot 2 starts open or closed (closed past the players of the map the game starts on): the other one after.
lan_slot_2="$(text_before 4)"
lan_slot_2_next=Open
if [[ "${lan_slot_2}" == "Open" ]]; then
    lan_slot_2_next=Closed
fi
expect "lan: right click on slot 2 (${lan_slot_2})" "$(text_after 4)" "${lan_slot_2_next}"
expect_next_entry 5 6
expect_closed 1 2 3 4 5 6

echo "Failed checks: ${fail}"
exit "${fail}"
