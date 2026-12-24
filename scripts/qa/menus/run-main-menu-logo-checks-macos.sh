#!/usr/bin/env bash
# The faction emblems of the main menu (MainMenu.wnd:WinFactionUS, ...GLA, ...China, ...Training, ...Skirmish and
# their "Medium" twins), checked in the real menus with -shellClicks, as EA's Zero Hour shows them:
#   - the main menu, when it first opens and after SOLO PLAY -> BACK: no emblem at all;
#   - SOLO PLAY with the mouse on no button: the five emblems, small;
#   - the mouse on USA, GLA, CHINA, GENERALS CHALLENGE or SKIRMISH: that emblem grows (its Medium twin), the other four
#     stay small; also after the mouse ran over all five buttons fast, several times.
# Each emblem is one of two windows, the small one or its Medium twin: shown means exactly one of them is shown once
# the transitions are over. Screenshots of each step go to <out dir>.
#
#   ./scripts/qa/menus/run-main-menu-logo-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# The game runs windowed at the given size (default 1920 1080) and takes the screen: only on a machine nobody uses
# (the gui-sandbox VM: run-main-menu-logo-checks-gui-sandbox.sh), never on someone's desktop and never in the CI.
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail
RUN_WITH_TIMEOUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../ci" && pwd)/run-with-timeout.sh"  # the game run with a time limit

APP="${1:?usage: run-main-menu-logo-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-main-menu-logo-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-150}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
fail=0

FACTIONS=(US GLA China Training Skirmish)
BUTTONS=(ButtonUSA ButtonGLA ButtonChina ButtonChallenge ButtonSkirmish)  # the button of each faction, in that order
NOWHERE="MainMenu.wnd:MainMenuRuler"  # the whole screen: its middle is on no button
SETTLE=2.5                             # seconds for the transitions to end

clicks=""
step() {  # step <step> <seconds before it>
    clicks+="${clicks:+;}$1,$2"
}
checkpoint() {  # checkpoint <name>: a marker line and the state of every emblem window, then a screenshot
    step "@state:CHECKPOINT-$1" "${SETTLE}"
    local faction
    for faction in "${FACTIONS[@]}"; do
        step "@state:MainMenu.wnd:WinFaction${faction}" 0
        step "@state:MainMenu.wnd:WinFaction${faction}Medium" 0
    done
    step "@screenshot" 0
}

step "@hover:${NOWHERE}" 8
checkpoint main-first
step "MainMenu.wnd:ButtonSinglePlayer" 0.5
step "@hover:${NOWHERE}" 0.2
checkpoint solo
for button in "${BUTTONS[@]}"; do
    step "@hover:MainMenu.wnd:${button}" 0.3
    checkpoint "hover-${button}"
done
for round in 1 2 3 4; do
    for button in "${BUTTONS[@]}"; do
        step "@hover:MainMenu.wnd:${button}" 0.05
    done
done
step "@hover:${NOWHERE}" 0.05
checkpoint solo-after-fast-hovers
for round in 1 2 3; do
    for button in "${BUTTONS[@]}" ButtonChallenge ButtonGLA; do
        step "@hover:MainMenu.wnd:${button}" 0.1
    done
done
checkpoint hover-ButtonGLA-after-fast-hovers
step "@hover:${NOWHERE}" 0.2
step "MainMenu.wnd:ButtonSingleBack" 0.5
checkpoint main-after-back
step "MainMenu.wnd:ButtonSinglePlayer" 0.5
step "@hover:${NOWHERE}" 0.2
checkpoint solo-again
step "@quit" 1

user="${WORK}/user"
mkdir -p "${user}"
printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${user}/Options.ini"
log="${OUT}/main-menu-logos.log"
CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
    "${RUN_WITH_TIMEOUT}" "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio -noUpdateCheck \
    -shellClicks "${clicks}" > "${log}" 2>&1
index=0
while IFS= read -r shot; do
    index=$((index + 1))
    mv "${shot}" "${OUT}/main-menu-logos-${WIDTH}x${HEIGHT}-${index}.png"
done < <(find "${user}" -name '*sshot_*.png' | sort)

shown() {  # shown <checkpoint> <window>: 1 when that window is shown at the checkpoint, 0 hidden, - not reported
    awk -v marker="SHELL_STATE window=CHECKPOINT-$1 " -v window="SHELL_STATE window=MainMenu.wnd:$2 " '
        index($0, "SHELL_STATE window=CHECKPOINT-") == 1 { inside = (index($0, marker) == 1); next }
        inside && index($0, window) == 1 { if (match($0, / hidden=[01]/)) { print 1 - substr($0, RSTART + 8, 1) } else { print "-" } exit }
    ' "${log}"
}

expect() {  # expect <description> <actual> <expected>
    if [[ "$2" == "$3" ]]; then
        echo "PASS  $1 ($2)"
    else
        echo "FAIL  $1 (got '$2', expected '$3')"
        fail=$((fail + 1))
    fi
}

emblems() {  # emblems <checkpoint>: per faction "<faction>=<small shown><medium shown>", e.g. "US=10 GLA=01 ..."
    local faction line=""
    for faction in "${FACTIONS[@]}"; do
        line+="${line:+ }${faction}=$(shown "$1" "WinFaction${faction}")$(shown "$1" "WinFaction${faction}Medium")"
    done
    echo "${line}"
}

expected() {  # expected <grown faction or "" or "none">: "none" no emblem, "" all five small, else that one grown
    local faction line=""
    for faction in "${FACTIONS[@]}"; do
        local state="10"
        if [[ "$1" == "none" ]]; then
            state="00"
        elif [[ "${faction}" == "$1" ]]; then
            state="01"
        fi
        line+="${line:+ }${faction}=${state}"
    done
    echo "${line}"
}

expect "the game ran the clicks to the end" "$(grep -a -c '^SHELL_QUIT' "${log}")" "1"
expect "main menu, first open: no emblem" "$(emblems main-first)" "$(expected none)"
expect "SOLO PLAY, the mouse on no button: five small emblems" "$(emblems solo)" "$(expected "")"
for index in "${!BUTTONS[@]}"; do
    expect "SOLO PLAY, the mouse on ${BUTTONS[${index}]}: its emblem grown" "$(emblems "hover-${BUTTONS[${index}]}")" \
        "$(expected "${FACTIONS[${index}]}")"
done
expect "SOLO PLAY after fast moves over the buttons: five small emblems" "$(emblems solo-after-fast-hovers)" "$(expected "")"
expect "SOLO PLAY, fast moves ending on GLA: GLA grown" "$(emblems hover-ButtonGLA-after-fast-hovers)" "$(expected GLA)"
expect "main menu after SOLO PLAY -> BACK: no emblem" "$(emblems main-after-back)" "$(expected none)"
expect "SOLO PLAY again: five small emblems" "$(emblems solo-again)" "$(expected "")"

echo "Failed checks: ${fail}"
exit "${fail}"
