#!/usr/bin/env bash
# The control bar's build queue stacks the same unit (GameClient/BuildQueueStacking.h; owner's playtest, 15/12/2026),
# checked in a real windowed game with -testMapBuild (the orders a click on a build button sends) and -shellClicks (the
# queue buttons' state through "@state", a click on them through the mouse as a player's):
#
#   ./scripts/qa/menus/run-build-queue-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# 1. War Factory: five Crusaders and a Humvee queued are two buttons, "x5" with the Crusader's picture and the Humvee
#    without a count; the third button is empty. A click on "x5" cancels one Crusader ("x4", the Humvee stays); a click
#    on the Humvee cancels it (the second button is empty, "x4" stays).
# 2. END's tech shipyard: three gunboats, a transport and a gunboat are three buttons in the order of production, "x3",
#    the transport, the gunboat (the same unit only stacks in a row). A click on the last gunboat cancels it, a click on
#    "x3" makes it "x2".
# Screenshots of the queue (the game's own) go to <out dir>. The map: make-build-queue-map.sh's BuildQueueTest folder,
# BUILD_QUEUE_MAP_DIR or <MENU_CHECKS_DATA>/BuildQueueTest. The game runs windowed at the given size (default 1920
# 1080): it takes the screen, so only on a machine nobody uses (the gui-sandbox VM: MENU_CHECKS=run-build-queue-checks-
# macos.sh MENU_CHECKS_DATA=<the map's parent> run-map-dialog-checks-gui-sandbox.sh), never on someone's desktop.
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail

APP="${1:?usage: run-build-queue-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-build-queue-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-240}"
MAP_DIR="${BUILD_QUEUE_MAP_DIR:-${MENU_CHECKS_DATA:-}/BuildQueueTest}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${MAP_DIR}/BuildQueueTest.map" ]] || { echo "no BuildQueueTest.map in '${MAP_DIR}' (make-build-queue-map.sh)" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
fail=0

QUEUE="ControlBar.wnd:ButtonQueue"

play() {  # play <name> <build orders> <clicks>: the test map windowed with a fresh user data folder; log <out>/<name>.log
    local name="$1" user="${WORK}/$1"
    mkdir -p "${user}/Maps"
    cp -R "${MAP_DIR}" "${user}/Maps/"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" >"${user}/Options.ini"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        perl -e 'alarm shift; exec @ARGV' "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio \
        -testMap "${user}/Maps/BuildQueueTest/BuildQueueTest.map" -testMapFaction FactionAmerica -testMapAI 1 \
        -testMapSeed 1 -testMapBuild "$2" -shellClicks "$3" >"${OUT}/${name}.log" 2>&1
    local index=0
    while IFS= read -r shot; do
        index=$((index + 1))
        mv "${shot}" "${OUT}/build-queue-${name}-${WIDTH}x${HEIGHT}-${index}.png"
    done < <(find "${user}" -name '*sshot_*.png' | sort)
}

state() {  # state <log> <window> <n>: the n-th SHELL_STATE line of that window
    grep -a "^SHELL_STATE window=$2 " "$1" | sed -n "$3p"
}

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

button() {  # button <log> <number 01..> <n>: "enabled text" of the n-th report of that queue button
    local line
    line="$(state "$1" "${QUEUE}$2" "$3")"
    echo "$(field "${line}" enabled) '$(field "${line}" text)'"
}

image() {  # image <log> <number> <n>: the picture of the n-th report of that queue button
    field "$(state "$1" "${QUEUE}$2" "$3")" image
}

report() {  # the reports of the first buttons, then a screenshot
    echo "@state:${QUEUE}01,$1;@state:${QUEUE}02,0;@state:${QUEUE}03,0;@state:${QUEUE}04,0;@screenshot,0.3"
}

# The orders come at logic frames 30 to 35, about a second into the game; the first report waits for them. A
# Crusader takes 10 s and a gunboat longer, so the first entry is still being built through all the reports.
# 1. The War Factory.
play factory "Factory,Command_ConstructAmericaTankCrusader,30;Factory,Command_ConstructAmericaTankCrusader,31;Factory,Command_ConstructAmericaTankCrusader,32;Factory,Command_ConstructAmericaTankCrusader,33;Factory,Command_ConstructAmericaTankCrusader,34;Factory,Command_ConstructAmericaVehicleHumvee,35" \
    "@game,2;$(report 4);@click:${QUEUE}01,1;$(report 1);@click:${QUEUE}02,1;$(report 1);@quit,1"
log="${OUT}/factory.log"
expect "the game runs the test map" "$(field "$(grep -a '^SHELL_GAME' "${log}" | head -1)" inGame)" "1"
expect "the six orders were sent" "$(grep -a -c '^TEST_MAP build .* can_make=ok' "${log}")" "6"
expect "five Crusaders are one button with x5" "$(button "${log}" 01 1)" "1 'x5'"
expect "the Humvee is the second button, no count" "$(button "${log}" 02 1)" "1 ''"
expect "the third button is empty" "$(button "${log}" 03 1)" "0 ''"
expect "the two buttons show two pictures" "$([[ "$(image "${log}" 01 1)" != "$(image "${log}" 02 1)" && "$(image "${log}" 01 1)" != "-" ]] && echo yes)" "yes"
expect "a click on x5 cancels one Crusader" "$(button "${log}" 01 2)" "1 'x4'"
expect "the Crusaders keep their picture" "$(image "${log}" 01 2)" "$(image "${log}" 01 1)"
expect "the Humvee stays" "$(button "${log}" 02 2) $(image "${log}" 02 2)" "1 '' $(image "${log}" 02 1)"
expect "a click on the Humvee cancels it" "$(button "${log}" 02 3)" "0 ''"
expect "the Crusaders stay x4" "$(button "${log}" 01 3)" "1 'x4'"
expect "both clicks reached the buttons" "$(grep -a -c "^SHELL_CLICK mouse window=${QUEUE}0[12] .* found=yes" "${log}")" "2"

# 2. END's tech shipyard.
play shipyard "ShipyardW1,Command_ConstructEndShipGunboat,30;ShipyardW1,Command_ConstructEndShipGunboat,31;ShipyardW1,Command_ConstructEndShipGunboat,32;ShipyardW1,Command_ConstructEndShipTransport,33;ShipyardW1,Command_ConstructEndShipGunboat,34" \
    "@game,2;$(report 4);@click:${QUEUE}03,1;$(report 1);@click:${QUEUE}01,1;$(report 1);@quit,1"
log="${OUT}/shipyard.log"
expect "the five orders were sent" "$(grep -a -c '^TEST_MAP build .* can_make=ok' "${log}")" "5"
expect "three gunboats in a row are one button with x3" "$(button "${log}" 01 1)" "1 'x3'"
expect "then the transport" "$(button "${log}" 02 1)" "1 ''"
expect "then the gunboat ordered after it, a button of its own" "$(button "${log}" 03 1) $(image "${log}" 03 1)" "1 '' $(image "${log}" 01 1)"
expect "the transport has its own picture" "$([[ "$(image "${log}" 02 1)" != "$(image "${log}" 01 1)" ]] && echo yes)" "yes"
expect "the fourth button is empty" "$(button "${log}" 04 1)" "0 ''"
expect "a click on the last gunboat cancels it" "$(button "${log}" 03 2)" "0 ''"
expect "x3 and the transport stay" "$(button "${log}" 01 2) $(button "${log}" 02 2)" "1 'x3' 1 ''"
expect "a click on x3 makes it x2" "$(button "${log}" 01 3)" "1 'x2'"

echo "Failed checks: ${fail}"
exit "${fail}"
