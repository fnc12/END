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
# 3. More than EA's 9 entries (the queue is limited by money only, 16/12/2026; the setup gives player0 $1000000): ten
#    Crusaders, five Humvees and eight Crusaders are 23 orders all taken, three buttons "x10", "x5", "x8" in that order
#    (the Crusaders' picture twice, the Humvee's between). A click on "x5" cancels one Humvee ("x4", the Humvee's $700
#    back); when the first Crusader rolls out "x10" is "x9". Headless, the same orders build their units in that order.
# 4. A thousand Rangers at the Barracks (all taken, money allows): one button holds 999 ("x999", the most an icon
#    shows), the 1000th Ranger is the second button; with -frameHitchLog the frames while the queue fills are listed.
# Screenshots of the queue (the game's own) go to <out dir>. The map: make-build-queue-map.sh's BuildQueueTest folder,
# BUILD_QUEUE_MAP_DIR or <MENU_CHECKS_DATA>/BuildQueueTest. The game runs windowed at the given size (default 1920
# 1080): it takes the screen, so only on a machine nobody uses (the gui-sandbox VM: MENU_CHECKS=run-build-queue-checks-
# macos.sh MENU_CHECKS_DATA=<the map's parent> run-map-dialog-checks-gui-sandbox.sh), never on someone's desktop.
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail
RUN_WITH_TIMEOUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../ci" && pwd)/run-with-timeout.sh"  # the game run with a time limit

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

play() {  # play <name> <build orders> <clicks> [game arguments]: the test map windowed with a fresh user data folder;
    # log <out>/<name>.log
    local name="$1" user="${WORK}/$1"
    mkdir -p "${user}/Maps"
    cp -R "${MAP_DIR}" "${user}/Maps/"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" >"${user}/Options.ini"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        "${RUN_WITH_TIMEOUT}" "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio \
        -testMap "${user}/Maps/BuildQueueTest/BuildQueueTest.map" -testMapFaction FactionAmerica -testMapAI 1 \
        -testMapSeed 1 -testMapBuild "$2" -shellClicks "$3" "${@:4}" >"${OUT}/${name}.log" 2>&1
    find "${user}" -name 'FrameHitches.log' -exec cp {} "${OUT}/${name}-FrameHitches.log" \;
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

orders() {  # orders <producer> <button> <count> <first frame> <per frame>: count build orders, per frame of them a frame
    local index list=""
    for ((index = 0; index < $3; index++)); do
        list+="${list:+;}$1,$2,$(($4 + index / $5))"
    done
    echo "${list}"
}

money() {  # money <log> <n>: the digits of the n-th report of the money display
    field "$(state "$1" ControlBar.wnd:MoneyDisplay "$2")" text | tr -cd '0-9'
}

# 3. More than 9 entries: 10 Crusaders, 5 Humvees, 8 Crusaders (frames 30 to 52).
crusader=Command_ConstructAmericaTankCrusader
humvee=Command_ConstructAmericaVehicleHumvee
mixed="$(orders Factory "${crusader}" 10 30 1);$(orders Factory "${humvee}" 5 40 1);$(orders Factory "${crusader}" 8 45 1)"
big_report() {
    echo "@state:${QUEUE}01,$1;@state:${QUEUE}02,0;@state:${QUEUE}03,0;@state:${QUEUE}04,0;@state:ControlBar.wnd:MoneyDisplay,0;@screenshot,0.3"
}
# The first Crusader starts at frame 30 and takes 10 s: the reports at about 6 and 8 s see it in production, the one
# at about 16 s after it rolled out (the second takes until about 21 s).
play mixed "${mixed}" "@game,2;$(big_report 4);@click:${QUEUE}02,1;$(big_report 1);$(big_report 8);@quit,1"
log="${OUT}/mixed.log"
expect "the 23 orders were all taken (EA's queue stopped at 9)" "$(grep -a -c '^TEST_MAP build .* can_make=ok' "${log}")" "23"
expect "none was refused as queue full" "$(grep -a -c '^TEST_MAP build .* can_make=queue_full' "${log}")" "0"
expect "10 Crusaders are the first button, x10" "$(button "${log}" 01 1)" "1 'x10'"
expect "5 Humvees are the second, x5" "$(button "${log}" 02 1)" "1 'x5'"
expect "8 Crusaders are the third, x8" "$(button "${log}" 03 1)" "1 'x8'"
expect "the fourth button is empty" "$(button "${log}" 04 1)" "0 ''"
expect "the first and third show the Crusader, the second the Humvee" \
    "$([[ "$(image "${log}" 01 1)" == "$(image "${log}" 03 1)" && "$(image "${log}" 01 1)" != "$(image "${log}" 02 1)" && "$(image "${log}" 02 1)" != "-" ]] && echo yes)" "yes"
expect "a click on x5 cancels one Humvee" "$(button "${log}" 02 2)" "1 'x4'"
expect "the Crusaders around it stay" "$(button "${log}" 01 2) $(button "${log}" 03 2)" "1 'x10' 1 'x8'"
money_before="$(money "${log}" 1)"
money_after="$(money "${log}" 2)"
expect "the Humvee's price comes back" "$((${money_after:-0} - ${money_before:-0}))" "700"
expect "when the first Crusader rolls out, x10 is x9" "$(button "${log}" 01 3)" "1 'x9'"
expect "the other runs stay" "$(button "${log}" 02 3) $(button "${log}" 03 3)" "1 'x4' 1 'x8'"

# Headless, the same orders, until all 23 are built: the units come out in the order of the queue (object ids are
# handed out in order of creation). The computer plays China, so every Crusader and Humvee is the player's.
user="${WORK}/order"
mkdir -p "${user}/Maps"
cp -R "${MAP_DIR}" "${user}/Maps/"
CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
    "${RUN_WITH_TIMEOUT}" "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -headless -noaudio \
    -testMap "${user}/Maps/BuildQueueTest/BuildQueueTest.map" -testMapFaction FactionAmerica -testMapAI 1 \
    -testMapAIFaction FactionChina -testMapSeed 1 -testMapFrames 11000 -testMapBuild "${mixed}" \
    -testMapListObjects "AmericaTankCrusader;AmericaVehicleHumvee" >"${OUT}/order.log" 2>&1
built="$(grep -a '^TEST_MAP list_object ' "${OUT}/order.log" | sed -E 's/.* id=([0-9]+) template=([A-Za-z]+) .*/\1 \2/' |
    sort -n | awk '{print $2}' | uniq -c | awk '{printf "%s%s:%d", (NR > 1 ? " " : ""), $2, $1}')"
expect "headless, the units roll out in the queue's order" "${built}" "AmericaTankCrusader:10 AmericaVehicleHumvee:5 AmericaTankCrusader:8"

# 4. A thousand Rangers: an icon holds 999, the 1000th is the next icon.
ranger=Command_ConstructAmericaInfantryRanger
play thousand "$(orders Barracks "${ranger}" 1000 30 50)" \
    "@game,2;@state:${QUEUE}01,4;@state:${QUEUE}02,0;@state:${QUEUE}03,0;@screenshot,0.3;@quit,1" -frameHitchLog 50
log="${OUT}/thousand.log"
expect "the 1000 orders were all taken" "$(grep -a -c '^TEST_MAP build .* can_make=ok' "${log}")" "1000"
expect "999 Rangers are the first button, x999" "$(button "${log}" 01 1)" "1 'x999'"
expect "the 1000th Ranger is the second button" "$(button "${log}" 02 1) $(image "${log}" 02 1)" "1 '' $(image "${log}" 01 1)"
expect "the third button is empty" "$(button "${log}" 03 1)" "0 ''"
if [[ -f "${OUT}/thousand-FrameHitches.log" ]]; then
    echo "INFO  frames over 50 ms while 1000 Rangers were queued:"
    grep -E '^.* (hitch|summary) ' "${OUT}/thousand-FrameHitches.log" | tail -20 | sed 's/^/      /'
fi

echo "Failed checks: ${fail}"
exit "${fail}"
