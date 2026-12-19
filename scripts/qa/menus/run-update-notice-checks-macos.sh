#!/usr/bin/env bash
# The main menu's line about a newer END (Common/UpdateCheck.h, GameClient/UpdateNoticeLine.h) and the Single Player
# menu without CUSTOM MISSION (GameClient/MenuButtonRemover.h), checked in the real menus with -shellClicks. The update
# check reads a fake latest.json from the disk (-updateCheckUrl file://...): nothing goes to the network.
#
#   ./scripts/qa/menus/run-update-notice-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# 1. A newer version (99.0.0): the line "END 99.0.0 is available - download" is shown over the version in the corner;
#    Single Player opens without CUSTOM MISSION (Steam's MainMenu.wnd has it) and BACK right under SKIRMISH; a click on
#    the line opens the download page (the log's UPDATE_NOTICE open line; the browser opens in that session).
# 2. The same version as the game's: no line.
# 3. -noUpdateCheck: no check, no line.
# Screenshots of the main menu and the Single Player menu go to <out dir>. The game runs windowed at the given size
# (default 1920 1080): it takes the screen, so only on a machine nobody uses (the gui-sandbox VM:
# run-update-notice-checks-gui-sandbox.sh), never on someone's desktop and never in the CI. Game data:
# CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail
RUN_WITH_TIMEOUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../ci" && pwd)/run-with-timeout.sh"  # the game run with a time limit

APP="${1:?usage: run-update-notice-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-update-notice-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-120}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
fail=0

NOTICE="MainMenu.wnd:EndUpdateNotice"

play() {  # play <name> <latest.json text or ""> <clicks> [more game arguments]: the game windowed with a fresh user data
          # folder; its log is <out>/<name>.log
    local name="$1" latest="$2" clicks="$3"
    shift 3
    local user="${WORK}/${name}"
    mkdir -p "${user}"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${user}/Options.ini"
    local source=()
    if [[ -n "${latest}" ]]; then
        printf '%s\n' "${latest}" > "${WORK}/${name}-latest.json"
        source=(-updateCheckUrl "file://${WORK}/${name}-latest.json")
    fi
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        "${RUN_WITH_TIMEOUT}" "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio \
        -updateCheckDevBuild "${source[@]}" "$@" -shellClicks "${clicks}" > "${OUT}/${name}.log" 2>&1
    local index=0
    while IFS= read -r shot; do
        index=$((index + 1))
        mv "${shot}" "${OUT}/update-notice-${name}-${WIDTH}x${HEIGHT}-${index}.png"
    done < <(find "${user}" -name '*sshot_*.png' | sort)
}

state() {  # state <log> <window> [n]: the n-th (default 1st) SHELL_STATE line of that window
    grep -a "^SHELL_STATE window=$2 " "$1" | sed -n "${3:-1}p"
}

field() {  # field <line> <name>: a value of a SHELL_ or UPDATE_ line (quoted values without their quotes)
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

# 1. A newer version: the line, the Single Player menu, the click.
play newer '{"version": "99.0.0", "commit": "0123456789", "url": "https://endrts.com/download/", "date": "2026-12-15"}' \
    "@state:${NOTICE},8;@state:MainMenu.wnd:MainMenuParent,0;@screenshot,0.5;MainMenu.wnd:ButtonSinglePlayer,1;@state:MainMenu.wnd:ButtonSkirmish,2;@state:MainMenu.wnd:ButtonSingleBack,0;@state:MainMenu.wnd:ButtonCustomMission,0;@state:MainMenu.wnd:EarthMap,0;@state:MainMenu.wnd:MapBorder,0;@screenshot,0.5;${NOTICE},1;@quit,2"
log="${OUT}/newer.log"
check="$(grep -a '^UPDATE_CHECK state=done' "${log}" | head -1)"
running="$(field "${check}" running)"
expect "the check read the fake latest.json" "$(field "${check}" latest)/$(field "${check}" newer)" "99.0.0/yes"
notice="$(state "${log}" "${NOTICE}")"
expect "the line is shown" "$(field "${notice}" found)/$(field "${notice}" hidden)" "yes/0"
expect "the line's text" "$(field "${notice}" text)" "END 99.0.0 is available - download"
expect "the line is in the bottom left corner" "$(( $(field "${notice}" x) < 40 && $(field "${notice}" y) > HEIGHT * 8 / 10 ))" "1"
expect "the Single Player menu has no CUSTOM MISSION" "$(field "$(state "${log}" MainMenu.wnd:ButtonCustomMission)" found)" "no"
expect "the button was taken out of the layout" "$(grep -a -c '^MENU_BUTTON removed=MainMenu.wnd:ButtonCustomMission' "${log}")" "1"
skirmish="$(state "${log}" MainMenu.wnd:ButtonSkirmish)"
back="$(state "${log}" MainMenu.wnd:ButtonSingleBack)"
earth="$(state "${log}" MainMenu.wnd:EarthMap)"
expect "SKIRMISH and BACK are shown" "$(field "${skirmish}" hidden)/$(field "${back}" hidden)" "0/0"
# BACK one step under SKIRMISH (the step of the buttons above it: 40 of 600 rows), the frame ends under BACK.
step=$(( $(field "${back}" y) - $(field "${skirmish}" y) ))
expect "BACK is right under SKIRMISH" "$(( step > 0 && step <= HEIGHT * 45 / 600 ))" "1"
frame_bottom=$(( $(field "${earth}" y) + $(field "${earth}" height) ))
back_bottom=$(( $(field "${back}" y) + $(field "${back}" height) ))
expect "the frame ends just under BACK" "$(( frame_bottom >= back_bottom && frame_bottom - back_bottom <= HEIGHT * 10 / 600 ))" "1"
expect "a click on the line opens the download page" "$(grep -a -c '^UPDATE_NOTICE open url=https://endrts.com/download/' "${log}")" "1"

# 2. The same version as the game's: no line.
play same "{\"version\": \"${running:-0.0.0}\", \"url\": \"https://endrts.com/download/\"}" "@state:${NOTICE},8;@screenshot,0.5;@quit,1"
log="${OUT}/same.log"
expect "the same version is not newer" "$(field "$(grep -a '^UPDATE_CHECK state=done' "${log}" | head -1)" newer)" "no"
expect "no line for the same version" "$(field "$(state "${log}" "${NOTICE}")" found)" "no"

# 3. Switched off.
play off '{"version": "99.0.0", "url": "https://endrts.com/download/"}' "@state:${NOTICE},8;@quit,1" -noUpdateCheck
log="${OUT}/off.log"
expect "-noUpdateCheck switches the check off" "$(field "$(grep -a '^UPDATE_CHECK' "${log}" | head -1)" reason)" "-noUpdateCheck"
expect "no line when off" "$(field "$(state "${log}" "${NOTICE}")" found)" "no"

echo "Failed checks: ${fail}"
exit "${fail}"
