#!/usr/bin/env bash
# The side mouse buttons in the menus and in a match (GameClient/MouseSideButtons.h), checked through the real menus with
# -shellClicks: "@mouse:back" and "@mouse:forward" press X1 and X2 through the mouse device's own events (SDL's
# SDL_BUTTON_X1 and X2), the screens' state is reported by "@state" lines.
#
#   ./scripts/qa/menus/run-mouse-side-button-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# 1. Skirmish setup: X2 (Forward) does nothing; X1 (Back) goes back to the main menu, as its BACK button does.
# 2. The skirmish map dialog: X1 closes it as Cancel, the game keeps its map.
# 3. Options over the main menu: X1 closes it.
# 4. The replay list: X1 goes back to the main menu.
# 5. In a match with nothing open over the game X1 does nothing: no in-game menu, the match goes on (Esc right after it
#    does open the menu, so the check sees the menu when it is there).
# 6. In a match X1 closes the General's Powers window (opened by the control bar's general's star) as its own close
#    button does, and opens no in-game menu; Esc still closes the window too, as before.
# The game runs windowed at the given size (default 1920 1080): it takes the screen, so only on a machine nobody uses
# (the gui-sandbox VM: MENU_CHECKS=run-mouse-side-button-checks-macos.sh run-map-dialog-checks-gui-sandbox.sh), never on
# someone's desktop and never in the CI. Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the
# number of failed checks.
set -uo pipefail
RUN_WITH_TIMEOUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../ci" && pwd)/run-with-timeout.sh"  # the game run with a time limit

APP="${1:?usage: run-mouse-side-button-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-mouse-side-button-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-180}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
fail=0

MAIN="MainMenu.wnd:MainMenuParent"
SCREEN="SkirmishGameOptionsMenu.wnd"
SKIRMISH="${SCREEN}:SkirmishGameOptionsMenuParent"
DIALOG="SkirmishMapSelectMenu.wnd:SkirmishMapSelectMenuParent"
OPTIONS="OptionsMenu.wnd:OptionsMenuParent"
REPLAYS="ReplayMenu.wnd:ParentReplayMenu"
QUIT_MENU="QuitMenu.wnd:ButtonReturn"
GENERALS_POWERS="GeneralsExpPoints.wnd:GenExpParent"
GENERAL_STAR="ControlBar.wnd:ButtonGeneral"
# From the main menu to the skirmish setup.
OPEN_SKIRMISH="MainMenu.wnd:ButtonSinglePlayer,6;MainMenu.wnd:ButtonSkirmish,2"

play() {  # play <name> <clicks>: the game windowed with a fresh user data folder; its log is <out>/<name>.log
    local name="$1" clicks="$2" user="${WORK}/$1"
    mkdir -p "${user}"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${user}/Options.ini"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        "${RUN_WITH_TIMEOUT}" "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio \
        -shellClicks "${clicks}" > "${OUT}/${name}.log" 2>&1
}

state() {  # state <log> <window> [n]: the n-th (default 1st) SHELL_STATE line of that window
    grep -a "^SHELL_STATE window=$2 " "$1" | sed -n "${3:-1}p"
}

field() {  # field <line> <name>: a value of a SHELL_ line (quoted values without their quotes)
    sed -E -n "s/.* $2=('([^']*)'|([^ ]*)).*/\\2\\3/p" <<<"$1"
}

shown() {  # shown <line>: "yes" when the window exists and is not hidden
    if [[ "$(field "$1" found)" == "yes" && "$(field "$1" hidden)" == "0" ]]; then echo yes; else echo no; fi
}

expect() {  # expect <description> <actual> <expected>
    if [[ "$2" == "$3" ]]; then
        echo "PASS  $1 ($2)"
    else
        echo "FAIL  $1 (got '$2', expected '$3')"
        fail=$((fail + 1))
    fi
}

sent() {  # sent <log>: how many side button presses went into the mouse device
    grep -a -c "^SHELL_MOUSE .* sent=yes" "$1"
}

# 1. Skirmish setup: Forward stays, Back goes to the main menu.
play skirmish "${OPEN_SKIRMISH};@state:${SKIRMISH},4;@mouse:forward,0.5;@state:${SKIRMISH},2;@mouse:back,0.5;@state:${SKIRMISH},3;@state:${MAIN},0;@quit,1"
log="${OUT}/skirmish.log"
expect "both side buttons went through the mouse" "$(sent "${log}")" "2"
expect "the skirmish setup is open" "$(shown "$(state "${log}" "${SKIRMISH}" 1)")" "yes"
expect "X2 (Forward) keeps the skirmish setup" "$(shown "$(state "${log}" "${SKIRMISH}" 2)")" "yes"
expect "X1 (Back) leaves the skirmish setup" "$(shown "$(state "${log}" "${SKIRMISH}" 3)")" "no"
expect "X1 (Back) shows the main menu" "$(shown "$(state "${log}" "${MAIN}")")" "yes"

# 2. The map dialog: Back is Cancel.
play map-dialog "${OPEN_SKIRMISH};${SCREEN}:ButtonSelectMap,4;@state:${SCREEN}:TextEntryMapDisplay,1;@state:${DIALOG},0;@click:SkirmishMapSelectMenu.wnd:RadioButtonSystemMaps,0.5;SkirmishMapSelectMenu.wnd:ListboxMap=Tournament Desert (2),0.5;@mouse:back,0.5;@state:${DIALOG},1;@state:${SKIRMISH},0;@state:${SCREEN}:TextEntryMapDisplay,0;@quit,1"
log="${OUT}/map-dialog.log"
map_before="$(field "$(state "${log}" "${SCREEN}:TextEntryMapDisplay" 1)" text)"
expect "the map dialog is open" "$(shown "$(state "${log}" "${DIALOG}" 1)")" "yes"
expect "another map was selected before X1" "$(grep -a -c "entry='Tournament Desert (2)' found=yes" "${log}")" "1"
expect "X1 (Back) closes the map dialog" "$(shown "$(state "${log}" "${DIALOG}" 2)")" "no"
expect "the skirmish setup stays" "$(shown "$(state "${log}" "${SKIRMISH}")")" "yes"
expect "X1 (Back) keeps the map (${map_before})" "$(field "$(state "${log}" "${SCREEN}:TextEntryMapDisplay" 2)" text)" "${map_before}"

# 3. Options over the main menu.
play options "MainMenu.wnd:ButtonOptions,6;@state:${OPTIONS},3;@mouse:back,0.5;@state:${OPTIONS},2;@state:${MAIN},0;@quit,1"
log="${OUT}/options.log"
expect "Options is open" "$(shown "$(state "${log}" "${OPTIONS}" 1)")" "yes"
expect "X1 (Back) closes Options" "$(shown "$(state "${log}" "${OPTIONS}" 2)")" "no"
expect "the main menu is shown" "$(shown "$(state "${log}" "${MAIN}")")" "yes"

# 4. The replay list.
play replays "MainMenu.wnd:ButtonLoadReplay,6;MainMenu.wnd:ButtonReplay,2;@state:${REPLAYS},3;@mouse:back,0.5;@state:${REPLAYS},3;@state:${MAIN},0;@quit,1"
log="${OUT}/replays.log"
expect "the replay list is open" "$(shown "$(state "${log}" "${REPLAYS}" 1)")" "yes"
expect "X1 (Back) leaves the replay list" "$(shown "$(state "${log}" "${REPLAYS}" 2)")" "no"
expect "the main menu is shown" "$(shown "$(state "${log}" "${MAIN}")")" "yes"

# 5. In a match nothing: no in-game menu, still in the match; Esc then opens the menu.
play match "${OPEN_SKIRMISH};${SCREEN}:ButtonStart,4;@game,40;@mouse:back,1;@mouse:forward,1;@state:${QUIT_MENU},1;@game,0;@key:escape,1;@state:${QUIT_MENU},1;@quit,1"
log="${OUT}/match.log"
games="$(grep -a '^SHELL_GAME' "${log}")"
expect "the match started" "$(field "$(sed -n 1p <<<"${games}")" inGame)" "1"
expect "both side buttons went through the mouse in the match" "$(sent "${log}")" "2"
expect "X1 (Back) opens no in-game menu" "$(shown "$(state "${log}" "${QUIT_MENU}" 1)")" "no"
expect "the match goes on after X1 and X2" "$(field "$(sed -n 2p <<<"${games}")" inGame)" "1"
expect "Esc after them opens the in-game menu (the check sees it)" "$(shown "$(state "${log}" "${QUIT_MENU}" 2)")" "yes"

# 6. The General's Powers window in a match: Back closes it, Esc too.
play generals-powers "${OPEN_SKIRMISH};${SCREEN}:ButtonStart,4;@game,40;${GENERAL_STAR},1;@state:${GENERALS_POWERS},1;@mouse:back,1;@state:${GENERALS_POWERS},0;@state:${QUIT_MENU},1;${GENERAL_STAR},1;@state:${GENERALS_POWERS},1;@key:escape,1;@state:${GENERALS_POWERS},0;@state:${QUIT_MENU},1;@quit,1"
log="${OUT}/generals-powers.log"
games="$(grep -a '^SHELL_GAME' "${log}")"
expect "the match started" "$(field "$(sed -n 1p <<<"${games}")" inGame)" "1"
expect "the side button went through the mouse in the match" "$(sent "${log}")" "1"
expect "the general's star opens the General's Powers window" "$(shown "$(state "${log}" "${GENERALS_POWERS}" 1)")" "yes"
expect "X1 (Back) closes the General's Powers window" "$(shown "$(state "${log}" "${GENERALS_POWERS}" 2)")" "no"
expect "X1 (Back) opens no in-game menu" "$(shown "$(state "${log}" "${QUIT_MENU}" 1)")" "no"
expect "the star opens the window again" "$(shown "$(state "${log}" "${GENERALS_POWERS}" 3)")" "yes"
expect "Esc closes the General's Powers window" "$(shown "$(state "${log}" "${GENERALS_POWERS}" 4)")" "no"
expect "Esc on the window opens no in-game menu" "$(shown "$(state "${log}" "${QUIT_MENU}" 2)")" "no"

echo "Failed checks: ${fail}"
exit "${fail}"
