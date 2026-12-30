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
# The hero's money of the map Corridors in a window: what the headless tests (run-corridors-map-tests-macos.sh) cannot
# see, the money in the control bar of a player who builds nothing and the cash bounty floating over Burton (+$125) at
# each kill (corridors.etg, "Money rules": EA's Cash Bounty, Player::doBountyForKill).
#
#   ./scripts/qa/maps/run-corridors-money-window-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# The map: the levels copy of the headless tests (corridors/levels-probe.etg: every 2 s, eight times, an enemy hacker
# next to Burton, who kills it; 625 each, 125 of bounty), the human on team 1 (Burton at HeroSpawn1, 300,1020) against
# two computer players, windowed at the given size (default 1280 720), the camera held on Burton. SHOT_START seconds
# after the game is up a screenshot, then SHOTS more SHOT_EVERY seconds apart (<out dir>/money-NNN.png; each line of the
# game's log and each screenshot with the seconds since the start: <out dir>/money.log, <out dir>/shots.txt). With
# the bounty window copy (corridors/bounty-window-probe.etg, its waypoint BountyTower=620,1250, CAMERA_AT=440,1150) the
# hackers die in turn by Burton and by his ally's Fire Base: the screenshots show whose bounty floats (the map's: only
# Burton's, the human's own; the eatext-probe.ini copy, the game's way: the Fire Base's too). Checked:
#   - Burton kills the hackers (TEST_MAP death ... killer_template=AmericaInfantryColonelBurton);
#   - screenshots after the first kill were taken (looking at them is the check of the money shown: the control bar's
#     money rising by 125 a kill, +$125 floating over Burton).
# The game takes the screen, so only on a machine nobody uses (the gui-sandbox VM:
#   MENU_CHECKS=../maps/run-corridors-money-window-checks-macos.sh MENU_CHECKS_DATA=<map folder>
#   ./scripts/qa/menus/run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1280 720"),
# never on someone's desktop and never in the CI. The map: MENU_CHECKS_DATA, a folder with Corridors/Corridors.endmap,
# the levels copy made on the Mac by corridors/build_corridors_map.py (--copy <folder> corridors/levels-probe.etg -).
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail

MAP=Corridors
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
APP="${1:?usage: run-corridors-money-window-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-corridors-money-window-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1280}"
HEIGHT="${4:-720}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-150}"
SHOT_START="${SHOT_START:-15}"
SHOT_EVERY="${SHOT_EVERY:-0.3}"
SHOTS="${SHOTS:-50}"
CAMERA_AT="${CAMERA_AT:-300,1020}"  # the point the camera is held on
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${MENU_CHECKS_DATA:-}/${MAP}/${MAP}.endmap" ]] || { echo "no ${MAP}/${MAP}.endmap in '${MENU_CHECKS_DATA:-}'" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
rm -f "${OUT}"/money-*.png "${OUT}/shots.txt"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
USER_DATA="${WORK}/user"
mkdir -p "${USER_DATA}/Maps"
cp -R "${MENU_CHECKS_DATA}/${MAP}" "${USER_DATA}/Maps/"
printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${USER_DATA}/Options.ini"

# The camera held on Burton, or CAMERA_AT (put back every few frames: a windowed game in a VM may scroll by itself).
cameras=""
for ((frame = 30; frame <= 900; frame += 5)); do
    cameras+="${cameras:+;}${CAMERA_AT},${frame}"
done
# The cursor on the command bar first: at an edge of the window it would scroll the camera.
hover="@hover:ControlBar.wnd:ControlBarParent"
clicks="@game,2;${hover},2;${hover},2;${hover},2;${hover},2;@screenshot,$((SHOT_START - 8))"
for _ in $(seq 1 "${SHOTS}"); do
    clicks+=";@screenshot,${SHOT_EVERY}"
done
clicks+=";@quit,2"
# Each line of the game's log with the seconds since the start: a reader stamps the new lines as they come.
START="$(python3 -I -c 'import time; print(time.time())')"
RAW="${WORK}/game.log"
: > "${RAW}"
( cd "${APP}/Contents/MacOS" &&
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${USER_DATA}" ./run.sh -win -noaudio \
        -testMap "${USER_DATA}/Maps/${MAP}/${MAP}.endmap" -testMapFaction FactionAmerica -testMapTeam 1 -testMapAI 2 \
        -testMapAIFaction 'FactionAmerica;FactionChina' -testMapAIStart '1;2' -testMapAITeam '1;2' -testMapSeed 1 \
        -testMapDeathLog -testMapCameraAt "${cameras}" -shellClicks "${clicks}" ) > "${RAW}" 2>&1 &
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
' "${START}" "${RAW}" "${GAME}" > "${OUT}/money.log" &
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
    name="money-$(printf %03d "${shot}").png"
    python3 -I -c 'import os, sys; print("%s %.2f" % (sys.argv[3], os.path.getmtime(sys.argv[1]) - float(sys.argv[2])))' \
        "${screenshot}" "${START}" "${name}" >> "${OUT}/shots.txt"
    mv "${screenshot}" "${OUT}/${name}"
    shot=$((shot + 1))
done < <(find "${USER_DATA}" -name '*sshot_*.png' -o -name 'Screenshot*.png' | sort)

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
log="${OUT}/money.log"
kills="$(grep -a -c -E ' TEST_MAP death frame=[0-9]+ victim=[0-9]+ template=ChinaInfantryHacker .* killer_template=AmericaInfantryColonelBurton ' "${log}")"
check "Burton kills the hackers (${kills})" "$([[ "${kills}" -ge 1 ]]; echo $?)"
first="$(grep -a -m1 -E ' TEST_MAP death frame=[0-9]+ victim=[0-9]+ template=ChinaInfantryHacker ' "${log}" | cut -d' ' -f1)"
after="$( [[ -n "${first}" ]] && awk -v t="${first}" '$2 >= t' "${OUT}/shots.txt" | wc -l | tr -d ' ' || echo 0)"
check "screenshots after the first kill (${after}, the kill at ${first:-none} s)" "$([[ "${after}" -ge 1 ]]; echo $?)"
echo "the kills (seconds since the start):"
grep -a -E ' TEST_MAP death frame=[0-9]+ victim=[0-9]+ template=ChinaInfantryHacker ' "${log}" | cut -d' ' -f1,3
echo "the screenshots:"
cat "${OUT}/shots.txt"

echo "corridors money window checks: ${fail} failed"
exit "${fail}"
