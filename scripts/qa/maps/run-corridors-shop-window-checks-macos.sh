#!/usr/bin/env bash
# Copyright 2026 fnc12
#
# This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
# License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
# version. This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the
# implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
# details. You should have received a copy of the GNU General Public License along with this program. If not, see
# <http://www.gnu.org/licenses/>.
#
# The shop and Burton's items of the map Corridors in a window: what the headless tests (run-corridors-map-tests-macos.sh)
# cannot do, the real keys Z, X and C of Burton's three active item slots (the command bar's buttons left of
# Attack-move, Guard and Stop), and what the player sees: the shop's command bar with the items and a price in the
# tooltip, the slots' pictures with their charges, the passive item (the camouflage) at the portrait's upgrade icons.
#
#   ./scripts/qa/maps/run-corridors-shop-window-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# The map: the shop window copy (corridors/shop-window-probe.etg and shop-window-probe.ini: the human has 10000 and the
# shop a fourth item, a second heal kit, so all three active slots hold one), the human on team 1 (Burton at
# HeroSpawn1, 300,1020, Shop1 at 250,1220) against two computer players, windowed at the given size (default 1280
# 720), the camera held between Burton and the shop. The clicks on the shop are -testMapBuild orders (at frames 90 to
# 150: the camouflage, two heal kits, the second heal kit, the air strike: Z, X and C in that order); Shop1 is selected at
# frame 160 (its command bar shown, the cursor on its heal kit's button: the tooltip with the price), Burton at
# SELECT_FRAME (default 450). Then, in the shell's clicks (seconds after the one before), the keys as the keyboard
# gives them (@key:z, @key:x, @key:c), a screenshot before and after each (<out dir>/shop-NNN.png; each line of the
# game's log and each screenshot with the seconds since the start: <out dir>/shop.log, <out dir>/shots.txt). Checked:
#   - the five purchases were sent, each affordable (TEST_MAP buy_item ... affordable=yes);
#   - each key was pressed after Burton was selected, and screenshots after the last key were taken (looking at them
#     is the check: Z takes a charge of the heal kit, 2 to 1; X uses the second heal kit, its slot empties (X is
#     also the game's Scatter key: the slot's hotkey goes first); C calls the air strike (in this copy at Burton's
#     own point), its charge used up, its slot empties).
# The game takes the screen, so only on a machine nobody uses (the gui-sandbox VM:
#   MENU_CHECKS=../maps/run-corridors-shop-window-checks-macos.sh MENU_CHECKS_DATA=<map folder>
#   ./scripts/qa/menus/run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1280 720"),
# never on someone's desktop and never in the CI. The map: MENU_CHECKS_DATA, a folder with Corridors/Corridors.endmap,
# the shop window copy made on the Mac by corridors/build_corridors_map.py (--copy <folder>
# corridors/shop-window-probe.etg corridors/shop-window-probe.ini).
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail

MAP=Corridors
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
APP="${1:?usage: run-corridors-shop-window-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-corridors-shop-window-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1280}"
HEIGHT="${4:-720}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-150}"
KEYS_START="${KEYS_START:-30}"  # seconds of the clicks before the first key (after the shop's screenshots)
SELECT_FRAME="${SELECT_FRAME:-450}"
# KILL_FRAME: Burton is killed at that frame (-testMapKill) after the purchases, so the keys go to the new Burton the
# map brings 10 s later, with the items kept (corridors.etg, "Burton dies"); none by default.
KILL_FRAME="${KILL_FRAME:-}"
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${MENU_CHECKS_DATA:-}/${MAP}/${MAP}.endmap" ]] || { echo "no ${MAP}/${MAP}.endmap in '${MENU_CHECKS_DATA:-}'" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
rm -f "${OUT}"/shop-*.png "${OUT}/shots.txt"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
USER_DATA="${WORK}/user"
mkdir -p "${USER_DATA}/Maps"
cp -R "${MENU_CHECKS_DATA}/${MAP}" "${USER_DATA}/Maps/"
printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${USER_DATA}/Options.ini"

# The camera held between Burton and the shop (put back every few frames: a windowed game in a VM may scroll by itself).
cameras=""
for ((frame = 30; frame <= 2400; frame += 5)); do
    cameras+="${cameras:+;}280,1100,${frame}"
done
HERO=AmericaInfantryColonelBurton
orders="Shop1,Command_CorridorsBuyCamouflage,90;Shop1,Command_CorridorsBuyHealKit,105;Shop1,Command_CorridorsBuyHealKit,120"
orders+=";Shop1,Command_CorridorsBuyProbeKit,135;Shop1,Command_CorridorsBuyAirStrike,150"
# The cursor on the command bar first: at an edge of the window it would scroll the camera. Then on the shop's heal
# kit's button (the tooltip), a screenshot every 2 s while the shop is selected, and the keys after Burton is.
hover="@hover:ControlBar.wnd:ControlBarParent"
button="@hover:ControlBar.wnd:ButtonCommand02"
clicks="@game,2;${hover},2;${hover},2;${button},2"
for _ in 1 2 3 4 5 6; do
    clicks+=";@screenshot,2"
done
clicks+=";${hover},1"
waited=$((2 + 2 + 2 + 2 + 6 * 2 + 1))
clicks+=";@screenshot,$((KEYS_START - waited > 1 ? KEYS_START - waited : 1));@screenshot,2"
clicks+=";@key:z,1;@screenshot,2;@key:x,1;@screenshot,2;@key:c,1;@screenshot,1;@screenshot,2;@quit,2"
# Each line of the game's log with the seconds since the start: a reader stamps the new lines as they come.
START="$(python3 -I -c 'import time; print(time.time())')"
RAW="${WORK}/game.log"
: > "${RAW}"
( cd "${APP}/Contents/MacOS" &&
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${USER_DATA}" ./run.sh -win -noaudio \
        -testMap "${USER_DATA}/Maps/${MAP}/${MAP}.endmap" -testMapFaction FactionAmerica -testMapTeam 1 -testMapAI 2 \
        -testMapAIFaction 'FactionAmerica;FactionChina' -testMapAIStart '1;2' -testMapAITeam '1;2' -testMapSeed 1 \
        -testMapBuild "${orders}" -testMapSelect "Shop1,160;${HERO},${SELECT_FRAME}" -testMapCameraAt "${cameras}" \
        ${KILL_FRAME:+-testMapKill "${HERO},NORMAL,${KILL_FRAME}"} -shellClicks "${clicks}" ) > "${RAW}" 2>&1 &
GAME=$!
python3 -I -u -c '
import os, sys, time
start, raw, game = float(sys.argv[1]), open(sys.argv[2], "rb"), int(sys.argv[3])
pending = b""
while True:
    chunk = raw.read()
    if chunk:
        pending += chunk
        *lines, pending = pending.split(b"\n")
        for line in lines:
            sys.stdout.buffer.write(b"%.2f " % (time.time() - start) + line + b"\n")
        continue
    try:
        os.kill(game, 0)
    except OSError:
        break
    time.sleep(0.05)
' "${START}" "${RAW}" "${GAME}" > "${OUT}/shop.log" &
READER=$!
for _ in $(seq 1 "${TIMEOUT_SECONDS}"); do
    kill -0 "${GAME}" 2> /dev/null || break
    sleep 1
done
pkill -P "${GAME}" 2> /dev/null
kill "${GAME}" 2> /dev/null
wait "${GAME}" 2> /dev/null
wait "${READER}" 2> /dev/null
shot=1
while IFS= read -r screenshot; do
    name="shop-$(printf %03d "${shot}").png"
    python3 -I -c 'import os, sys; print("%s %.2f" % (sys.argv[3], os.path.getmtime(sys.argv[1]) - float(sys.argv[2])))' \
        "${screenshot}" "${START}" "${name}" >> "${OUT}/shots.txt"
    mv "${screenshot}" "${OUT}/${name}"
    shot=$((shot + 1))
done < <(find "${USER_DATA}" -name '*sshot_*.png' -o -name 'Screenshot*.png' | sort)

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
log="${OUT}/shop.log"
bought="$(grep -a -c -E ' TEST_MAP buy_item frame=[0-9]+ .* affordable=yes$' "${log}")"
check "the five purchases were sent, each affordable (${bought}; the logic's result is the headless tests' and the screenshots')" \
    "$([[ "${bought}" == 5 ]]; echo $?)"
selected="$(grep -a -m1 -E " TEST_MAP select frame=${SELECT_FRAME} " "${log}" | cut -d' ' -f1)"
keys="$(grep -a -E ' SHELL_KEY key=[xzc]$' "${log}" | cut -d' ' -f1 | paste -sd' ' -)"
check "the keys Z, X, C pressed after Burton was selected (at ${selected:-none} s; the keys at ${keys:-none} s)" \
    "$([[ -n "${selected}" && -n "${keys}" ]] && python3 -I -c "import sys; s=float('${selected}'); k=[float(x) for x in '${keys}'.split()]; sys.exit(0 if len(k) == 3 and min(k) > s else 1)"; echo $?)"
last="$(grep -a -E ' SHELL_KEY key=c$' "${log}" | tail -1 | cut -d' ' -f1)"
after="$( [[ -n "${last}" ]] && awk -v t="${last}" '$2 >= t' "${OUT}/shots.txt" | wc -l | tr -d ' ' || echo 0)"
check "screenshots after the last key (${after})" "$([[ "${after}" -ge 1 ]]; echo $?)"
echo "the purchases, the selections and the keys (seconds since the start):"
grep -a -E ' (TEST_MAP (buy_item|select) |SHELL_KEY )' "${log}" | cut -c1-160
echo "the screenshots:"
cat "${OUT}/shots.txt"

echo "corridors shop window checks: ${fail} failed"
exit "${fail}"
