#!/usr/bin/env bash
# The build buttons' "Requires:" line names each alternative of an "or" prerequisite once
# (GameClient/AlternativeRequirementNames.h; owner's report, 15/12/2026: "Requires: Arms Dealer or Arms Dealer"), checked
# in a real windowed game with -testMapSelect (the player selects the tech shipyard) and -shellClicks ("@hover" rests the
# mouse on a build button, "@state" reads the tooltip's text):
#
#   ./scripts/qa/menus/run-requires-tooltip-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# A GLA player owns END's tech shipyard and no War Factory or Arms Dealer. The gunboat needs any faction's War Factory
# or Arms Dealer (scripts/qa/maps/shipyard/map.ini: twelve templates of two display names): its tooltip
# says "Requires: War Factory or Arms Dealer", each name once. A screenshot of the tooltip goes to <out dir>. The map:
# make-requires-tooltip-map.sh's RequiresTooltipTest folder, REQUIRES_TOOLTIP_MAP_DIR or
# <MENU_CHECKS_DATA>/RequiresTooltipTest. The game runs windowed at the given size (default 1920 1080): it takes the
# screen, so only on a machine nobody uses (the gui-sandbox VM: MENU_CHECKS=run-requires-tooltip-checks-macos.sh
# MENU_CHECKS_DATA=<the map's parent> run-map-dialog-checks-gui-sandbox.sh), never on someone's desktop.
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail
RUN_WITH_TIMEOUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../ci" && pwd)/run-with-timeout.sh"  # the game run with a time limit

APP="${1:?usage: run-requires-tooltip-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-requires-tooltip-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-240}"
MAP_DIR="${REQUIRES_TOOLTIP_MAP_DIR:-${MENU_CHECKS_DATA:-}/RequiresTooltipTest}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${MAP_DIR}/RequiresTooltipTest.map" ]] || { echo "no RequiresTooltipTest.map in '${MAP_DIR}' (make-requires-tooltip-map.sh)" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
fail=0

GUNBOAT="ControlBar.wnd:ButtonCommand02"
DESCRIPTION="ControlBarPopupDescription.wnd:StaticTextDescription"

expect() {  # expect <description> <actual> <expected>
    if [[ "$2" == "$3" ]]; then
        echo "PASS  $1 ($2)"
    else
        echo "FAIL  $1 (got '$2', expected '$3')"
        fail=$((fail + 1))
    fi
}

user="${WORK}/user"
mkdir -p "${user}/Maps"
cp -R "${MAP_DIR}" "${user}/Maps/"
printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" >"${user}/Options.ini"
log="${OUT}/requires.log"
CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
    "${RUN_WITH_TIMEOUT}" "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio \
    -testMap "${user}/Maps/RequiresTooltipTest/RequiresTooltipTest.map" -testMapFaction FactionGLA -testMapAI 1 \
    -testMapSeed 1 -testMapSelect "ShipyardW1,30" \
    -shellClicks "@game,3;@state:${GUNBOAT},5;@hover:${GUNBOAT},0.5;@state:${DESCRIPTION},2;@screenshot,0.2;@quit,1" \
    >"${log}" 2>&1
while IFS= read -r shot; do
    mv "${shot}" "${OUT}/requires-tooltip-${WIDTH}x${HEIGHT}.png"
done < <(find "${user}" -name '*sshot_*.png' | sort | tail -1)

# The tooltip's text spans lines: the report from its SHELL_STATE line to the closing quote.
description="$(awk -v window="${DESCRIPTION}" 'index($0, "SHELL_STATE window=" window " ") == 1 {on = 1} on {print} on && /'"'"'$/ {exit}' "${log}")"
expect "the game runs the test map" "$(grep -a '^SHELL_GAME' "${log}" | head -1 | sed -E -n 's/.* inGame=([0-9]).*/\1/p')" "1"
expect "the gunboat's build button is shown" "$(grep -a "^SHELL_STATE window=${GUNBOAT} " "${log}" | head -1 | sed -E -n 's/.* hidden=([0-9]).*/\1/p')" "0"
expect "the mouse rests on it" "$(grep -a -c "^SHELL_HOVER window=${GUNBOAT} .* found=yes" "${log}")" "1"
expect "the tooltip is shown" "$(sed -E -n '1s/.* hidden=([0-9]).*/\1/p' <<<"${description}")" "0"
expect "it requires a War Factory or an Arms Dealer, each named once" \
    "$(grep -c -F 'Requires: War Factory or Arms Dealer' <<<"${description}")" "1"
expect "no name is repeated" "$(grep -c -E 'Arms Dealer or Arms Dealer|War Factory or War Factory' <<<"${description}")" "0"
echo "${description}"

echo "Failed checks: ${fail}"
exit "${fail}"
