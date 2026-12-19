#!/usr/bin/env bash
# The skirmish map dialog (GameClient/MapSelectDialog.h), checked through the real menus with -shellClicks: the clicks
# and keys go through the window manager as a player's do, the dialog's state is reported by "@state" lines.
#
#   ./scripts/qa/menus/run-map-dialog-checks-macos.sh <END.app or GeneralsXZH.app with EndMaps.big> <out dir> [width height]
#
# 1. Modal (the owner's bug of 14/12/2026): with the dialog open, a click on an AI player's difficulty and on a check box
#    of the screen behind changes nothing; the dialog covers the whole screen and stays shown.
# 2. Esc closes it as Cancel: the map stays.
# 3. END Maps: its own tab lists "Straight to Hormuz", Official Maps does not; Enter accepts the selected map and START
#    plays it.
# 4. The last chosen tab is remembered (Options.ini's MapDialogTab): Official Maps clicked and the dialog cancelled,
#    the game quit; started again with the same user data, the dialog opens on Official Maps, though the game's map
#    (Straight to Hormuz) is in END Maps.
# 5. Under the preview (16/12/2026, the owner: "where can I see the map's description?"): the selected map's name, its
#    players, its author and its description, for Straight to Hormuz and Pripyat V3 (END Maps), and only the name and
#    players for an EA map (Tournament Desert).
# Screenshots of the open dialog (the game's own, from its user data folder) go to <out dir>. The game runs windowed at
# the given size (default 1920 1080): it takes the screen, so only on a machine nobody uses (the gui-sandbox VM:
# run-map-dialog-checks-gui-sandbox.sh), never on someone's desktop and never in the CI. Game data:
# CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail
RUN_WITH_TIMEOUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../ci" && pwd)/run-with-timeout.sh"  # the game run with a time limit

APP="${1:?usage: run-map-dialog-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-map-dialog-checks-macos.sh <app> <out dir> [width height]}"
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

DIALOG="SkirmishMapSelectMenu.wnd"
SCREEN="SkirmishGameOptionsMenu.wnd"
# From the main menu to the open dialog.
OPEN="MainMenu.wnd:ButtonSinglePlayer,6;MainMenu.wnd:ButtonSkirmish,2;${SCREEN}:ButtonSelectMap,4"

play() {  # play <name> <clicks> [user data]: the game windowed with a fresh user data folder (or that of an earlier
          # run, the game started again); its log is <out>/<name>.log
    local name="$1" clicks="$2" user="${WORK}/${3:-$1}"
    mkdir -p "${user}"
    [[ -f "${user}/Options.ini" ]] || printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${user}/Options.ini"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        "${RUN_WITH_TIMEOUT}" "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio \
        -shellClicks "${clicks}" > "${OUT}/$1.log" 2>&1
    # The game's screenshots (sshot_<time>.png; on macOS "Screenshots\" is a part of the file's name), in their order.
    local index=0
    while IFS= read -r shot; do
        index=$((index + 1))
        mv "${shot}" "${OUT}/map-dialog-${name}-${WIDTH}x${HEIGHT}-${index}.png"
    done < <(find "${user}" -name '*sshot_*.png' | sort)
}

state() {  # state <log> <window> [n]: the n-th (default 1st) SHELL_STATE line of that window
    grep -a "^SHELL_STATE window=$2 " "$1" | sed -n "${3:-1}p"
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

contains() {  # contains <description> <text> <part> [yes|no]
    local found=no
    [[ "|$2|" == *"|$3|"* ]] && found=yes
    expect "$1" "${found}" "${4:-yes}"
}

# 1. Modal: the screen behind takes no click.
play modal "${OPEN};@display,1;@state:${DIALOG}:SkirmishMapSelectMenuParent,0;@state:${SCREEN}:ComboBoxPlayer1,0;@state:${SCREEN}:CheckboxLimitSuperweapons,0;@screenshot,0.5;@click:${SCREEN}:ComboBoxPlayer1,1;@state:${SCREEN}:ComboBoxPlayer1,0.5;@click:${SCREEN}:CheckboxLimitSuperweapons,0.5;@state:${SCREEN}:CheckboxLimitSuperweapons,0.5;@state:${DIALOG}:SkirmishMapSelectMenuParent,0;@state:${DIALOG}:ListboxMap,0;@screenshot,0.5;@quit,2"
log="${OUT}/modal.log"
display="$(grep -a '^SHELL_DISPLAY' "${log}" | head -1)"
dialog="$(state "${log}" "${DIALOG}:SkirmishMapSelectMenuParent")"
expect "the game runs at ${WIDTH}x${HEIGHT}" "$(field "${display}" width)x$(field "${display}" height)" "${WIDTH}x${HEIGHT}"
expect "the dialog is open" "$(field "${dialog}" found)/$(field "${dialog}" hidden)" "yes/0"
expect "the dialog is modal" "$(field "${dialog}" modal)" "1"
expect "the dialog covers the screen" "$(field "${dialog}" x),$(field "${dialog}" y) $(field "${dialog}" width)x$(field "${dialog}" height)" "0,0 ${WIDTH}x${HEIGHT}"
combo_before="$(state "${log}" "${SCREEN}:ComboBoxPlayer1" 1)"
combo_after="$(state "${log}" "${SCREEN}:ComboBoxPlayer1" 2)"
expect "the mouse reached the AI player's difficulty" "$(grep -a -c "^SHELL_CLICK mouse window=${SCREEN}:ComboBoxPlayer1 .* found=yes" "${log}")" "1"
expect "a click on the AI player's difficulty behind the dialog opens nothing" "$(field "${combo_after}" open)" "0"
expect "the AI player stays as it was" "$(field "${combo_after}" text)" "$(field "${combo_before}" text)"
check_before="$(state "${log}" "${SCREEN}:CheckboxLimitSuperweapons" 1)"
check_after="$(state "${log}" "${SCREEN}:CheckboxLimitSuperweapons" 2)"
expect "a click on a check box behind the dialog changes nothing" "$(field "${check_after}" checked)" "$(field "${check_before}" checked)"
dialog_after="$(state "${log}" "${DIALOG}:SkirmishMapSelectMenuParent" 2)"
list_after="$(state "${log}" "${DIALOG}:ListboxMap")"
expect "after the clicks the dialog is still open and modal" "$(field "${dialog_after}" hidden)/$(field "${dialog_after}" modal)" "0/1"
expect "after the clicks its map list is shown" "$(field "${list_after}" hidden)" "0"

# 2. Esc is Cancel: another map selected in the list, Esc, and the game keeps its map.
play escape "${OPEN};@state:${SCREEN}:TextEntryMapDisplay,1;@click:${DIALOG}:RadioButtonSystemMaps,0.5;${DIALOG}:ListboxMap=Tournament Desert (2),0.5;@key:escape,0.5;@state:${DIALOG}:SkirmishMapSelectMenuParent,1;@state:${SCREEN}:TextEntryMapDisplay,0;@quit,2"
log="${OUT}/escape.log"
map_before="$(field "$(state "${log}" "${SCREEN}:TextEntryMapDisplay" 1)" text)"
expect "another map was selected before Esc" "$(grep -a -c "entry='Tournament Desert (2)' found=yes" "${log}")" "1"
expect "Esc closes the dialog" "$(field "$(state "${log}" "${DIALOG}:SkirmishMapSelectMenuParent")" found)" "no"
expect "Esc keeps the map (${map_before})" "$(field "$(state "${log}" "${SCREEN}:TextEntryMapDisplay" 2)" text)" "${map_before}"

# 3. The END Maps tab, Enter, and the game starts on its map.
play end-maps "${OPEN};@click:${DIALOG}:RadioButtonSystemMaps,1;@state:${DIALOG}:ListboxMap,0.5;@click:${DIALOG}:RadioButtonEndMaps,0.5;@state:${DIALOG}:RadioButtonEndMaps,0.5;@state:${DIALOG}:ListboxMap,0;${DIALOG}:ListboxMap=Straight to Hormuz (4),0.5;@screenshot,1;@key:enter,1;@state:${DIALOG}:SkirmishMapSelectMenuParent,1;@state:${SCREEN}:TextEntryMapDisplay,0;${SCREEN}:ButtonStart,1;@game,40;@quit,1"
log="${OUT}/end-maps.log"
official="$(state "${log}" "${DIALOG}:ListboxMap" 1)"
end_maps="$(state "${log}" "${DIALOG}:ListboxMap" 2)"
expect "Official Maps lists EA's maps" "$(( $(field "${official}" entries) > 10 ))" "1"
contains "Official Maps does not list Straight to Hormuz again" "$(field "${official}" items)" "Straight to Hormuz (4)" no
expect "the END Maps tab is selected" "$(field "$(state "${log}" "${DIALOG}:RadioButtonEndMaps")" selected)" "1"
contains "END Maps lists Straight to Hormuz" "$(field "${end_maps}" items)" "Straight to Hormuz (4)"
contains "END Maps lists no EA map" "$(field "${end_maps}" items)" "Tournament Desert (2)" no
expect "the map list selects Straight to Hormuz" "$(grep -a -c "entry='Straight to Hormuz (4)' found=yes" "${log}")" "1"
expect "Enter closes the dialog" "$(field "$(state "${log}" "${DIALOG}:SkirmishMapSelectMenuParent")" found)" "no"
expect "Enter takes the map" "$(field "$(state "${log}" "${SCREEN}:TextEntryMapDisplay")" text)" "Straight to Hormuz (4)"
game="$(grep -a '^SHELL_GAME' "${log}" | head -1)"
# The map's path with either separator, in any case.
started_map="$(field "${game}" map | tr '\\' '/' | tr '[:upper:]' '[:lower:]')"
expect "START plays Straight to Hormuz" "$(field "${game}" inGame) ${started_map}" "1 maps/straight to hormuz/straight to hormuz.endmap"

# 4. The last chosen tab, also after the game is started again.
play remember-1 "${OPEN};@state:${DIALOG}:RadioButtonEndMaps,0;@click:${DIALOG}:RadioButtonSystemMaps,0.5;@key:escape,0.5;@quit,2" remember
log="${OUT}/remember-1.log"
expect "with no tab chosen yet it opens on END Maps (the game's map)" "$(field "$(state "${log}" "${DIALOG}:RadioButtonEndMaps")" selected)" "1"
expect "the chosen tab is written to Options.ini" "$(grep -a -c '^MapDialogTab = Official' "${WORK}/remember/Options.ini")" "1"
play remember-2 "${OPEN};@state:${DIALOG}:RadioButtonSystemMaps,0;@state:${DIALOG}:RadioButtonEndMaps,0;@state:${DIALOG}:ListboxMap,0;@screenshot,0.5;@quit,2" remember
log="${OUT}/remember-2.log"
expect "started again, it opens on the tab chosen last (Official Maps)" "$(field "$(state "${log}" "${DIALOG}:RadioButtonSystemMaps")" selected)/$(field "$(state "${log}" "${DIALOG}:RadioButtonEndMaps")" selected)" "1/0"
contains "and lists EA's maps" "$(field "$(state "${log}" "${DIALOG}:ListboxMap")" items)" "Tournament Desert (2)"

# 5. The map's text under the preview.
INFO="${DIALOG}:ListboxMapInfo"
play map-info "${OPEN};@click:${DIALOG}:RadioButtonEndMaps,1;${DIALOG}:ListboxMap=Straight to Hormuz (4),0.5;@state:${INFO},0.5;@screenshot,0.5;${DIALOG}:ListboxMap=Pripyat V3 (2),0.5;@state:${INFO},0.5;@screenshot,0.5;@click:${DIALOG}:RadioButtonSystemMaps,0.5;${DIALOG}:ListboxMap=Tournament Desert (2),0.5;@state:${INFO},0.5;@screenshot,0.5;@quit,2"
log="${OUT}/map-info.log"
hormuz_info="$(state "${log}" "${INFO}" 1)"
pripyat_info="$(state "${log}" "${INFO}" 2)"
ea_info="$(state "${log}" "${INFO}" 3)"
expect "the map's text is shown under the preview" "$(field "${hormuz_info}" found)/$(field "${hormuz_info}" hidden)" "yes/0"
contains "Straight to Hormuz: its name" "$(field "${hormuz_info}" items)" "Straight to Hormuz"
contains "Straight to Hormuz: its players" "$(field "${hormuz_info}" items)" "Players: 4"
contains "Straight to Hormuz: its author" "$(field "${hormuz_info}" items)" "Author: fnc12"
contains "Straight to Hormuz: its description, the derricks" "$(field "${hormuz_info}" items)" "The oil derricks pay more as the fighting intensifies."
contains "Straight to Hormuz: its description, the shipyards" "$(field "${hormuz_info}" items)" "Four shipyards stand on the coasts. A destroyed shipyard cannot be rebuilt."
contains "Pripyat V3: its name" "$(field "${pripyat_info}" items)" "Pripyat V3"
contains "Pripyat V3: its players" "$(field "${pripyat_info}" items)" "Players: 2"
contains "Pripyat V3: its author" "$(field "${pripyat_info}" items)" "Author: belzebubukas"
contains "Pripyat V3: its description" "$(field "${pripyat_info}" items)" "1v1 map by belzebubukas."
contains "Pripyat V3: no text of the map before" "$(field "${pripyat_info}" items)" "Author: fnc12" no
expect "Tournament Desert (EA): only its name and players" "$(field "${ea_info}" items)" "Tournament Desert|Players: 2"

echo "Failed checks: ${fail}"
exit "${fail}"
