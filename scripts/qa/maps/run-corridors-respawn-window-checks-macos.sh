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
# Burton's respawn of the map Corridors in a window: what the headless tests (run-corridors-map-tests-macos.sh) cannot
# see, the camera of his player gliding to the new Burton (corridors.etg, "Burton dies": camera.move_to in 1 s, easing
# in and out 0.25 s) while the map's respawn sound plays (sound.play_for, CorridorsRespawn carried in the map file).
#
#   ./scripts/qa/maps/run-corridors-respawn-window-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# The human on team 2 (Burton enters at HeroSpawn2, 2700,1020, by the GLA's hospital) against two computer players,
# windowed at the given size (default 1280 720: about 1 MB a screenshot). Burton is killed at frame 300 (-testMapKill); the camera is held at
# the other end of the map (300,1020, the first team's hospital) until frame 590; at frame 600 the new Burton comes and
# the camera glides to him. SHOT_START seconds after the game is up (in the VM frame 600 comes 24 to 40 s after the start)
# a screenshot, then SHOTS more SHOT_EVERY seconds apart (a screenshot takes the VM about a second;
# <out dir>/respawn-NNN.png), each line of the game's
# log and each screenshot with the seconds since the start (<out dir>/respawn.log, <out dir>/shots.txt: "NN seconds"),
# so the screenshots around the move can be told by the time of its trigger_camera line. Checked:
#   - the map's respawn sound is registered from the map file and played for the human at the respawn (the audio
#     manager is asked for it: -testMapAudioLog, also with -noaudio);
#   - the human's camera is moved to the new Burton (TEST_MAP trigger_camera ... result=moved);
#   - screenshots before and after the move were taken (looking at them is the check of the glide itself).
# The game takes the screen, so only on a machine nobody uses (the gui-sandbox VM:
#   MENU_CHECKS=../maps/run-corridors-respawn-window-checks-macos.sh MENU_CHECKS_DATA=<map folder>
#   ./scripts/qa/menus/run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1280 720"),
# never on someone's desktop and never in the CI. The map: MENU_CHECKS_DATA, a folder with Corridors/Corridors.endmap,
# made on the Mac by corridors/build_corridors_map.py (CORRIDORS_RING_MAP_ONLY=<folder>
# run-corridors-ring-window-checks-macos.sh <end-editor-cli>). Game data: CNC_GENERALS_ZH_PATH (default
# ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail

MAP=Corridors
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
APP="${1:?usage: run-corridors-respawn-window-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-corridors-respawn-window-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1280}"
HEIGHT="${4:-720}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-150}"
SHOT_START="${SHOT_START:-15}"
SHOT_EVERY="${SHOT_EVERY:-0.3}"
SHOTS="${SHOTS:-70}"
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${MENU_CHECKS_DATA:-}/${MAP}/${MAP}.endmap" ]] || { echo "no ${MAP}/${MAP}.endmap in '${MENU_CHECKS_DATA:-}'" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
rm -f "${OUT}"/respawn-*.png "${OUT}/shots.txt"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
USER_DATA="${WORK}/user"
mkdir -p "${USER_DATA}/Maps"
cp -R "${MENU_CHECKS_DATA}/${MAP}" "${USER_DATA}/Maps/"
printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${USER_DATA}/Options.ini"

# The camera held at the first team's hospital (put back on its point every few frames: a windowed game in a VM may
# scroll by itself) until shortly before the respawn.
cameras=""
for ((frame = 90; frame <= 590; frame += 5)); do
    cameras+="${cameras:+;}300,1020,${frame}"
done
# The cursor on the command bar first (several times: the first ones may come before the map is up): at an edge of the
# window it scrolls the camera, and a scroll of the player's own ends a scripted camera move (View::userScrollBy), as it
# ends a follow (run-camera-follow-window-checks-macos.sh).
hover="@hover:ControlBar.wnd:ControlBarParent"
clicks="@game,2;${hover},2;${hover},2;${hover},2;${hover},2;@screenshot,$((SHOT_START - 8))"
for _ in $(seq 1 "${SHOTS}"); do
    clicks+=";@screenshot,${SHOT_EVERY}"
done
clicks+=";@quit,2"
# Each line of the game's log with the seconds since the start (the screenshots are told apart by their files' times):
# a reader stamps the new lines of the game's own log as they come.
START="$(python3 -I -c 'import time; print(time.time())')"
RAW="${WORK}/game.log"
: > "${RAW}"
( cd "${APP}/Contents/MacOS" &&
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${USER_DATA}" ./run.sh -win -noaudio \
        -testMap "${USER_DATA}/Maps/${MAP}/${MAP}.endmap" -testMapFaction FactionAmerica -testMapTeam 2 -testMapAI 2 \
        -testMapAIFaction 'FactionChina;FactionGLA' -testMapAIStart '1;2' -testMapAITeam '1;2' -testMapSeed 1 \
        -testMapKill 'AmericaInfantryColonelBurton,NORMAL,300' -testMapAudioLog -testMapDeathLog -testMapCameraAt "${cameras}" \
        -shellClicks "${clicks}" ) > "${RAW}" 2>&1 &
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
' "${START}" "${RAW}" "${GAME}" > "${OUT}/respawn.log" &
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
    name="respawn-$(printf %03d "${shot}").png"
    python3 -I -c 'import os, sys; print("%s %.2f" % (sys.argv[3], os.path.getmtime(sys.argv[1]) - float(sys.argv[2])))' \
        "${screenshot}" "${START}" "${name}" >> "${OUT}/shots.txt"
    mv "${screenshot}" "${OUT}/${name}"
    shot=$((shot + 1))
done < <(find "${USER_DATA}" -name '*sshot_*.png' -o -name 'Screenshot*.png' | sort)

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
log="${OUT}/respawn.log"
has() { grep -a -q -E "$1" "${log}"; echo $?; }
check "the map's respawn sound is registered from the map file" "$(has "\\[MapAudio\\] registered sound 'CorridorsRespawn' ")"
check "Burton is killed at frame 300" "$(has ' TEST_MAP death frame=300 victim=[0-9]+ template=AmericaInfantryColonelBurton ')"
check "the camera is held at the first team's hospital before the respawn" \
    "$(has ' TEST_MAP camera_at frame=590 x=300\.0 y=1020\.0 ')"
check "at the respawn (frame 600) the human hears the respawn sound" \
    "$(has ' TEST_MAP trigger_sound frame=600 sound=CorridorsRespawn for=player[0-9]+ at=nowhere result=played$')"
check "... the audio manager is asked for it" "$(has ' TEST_MAP audio frame=600 event=CorridorsRespawn ')"
check "at the respawn the human's camera glides to the new Burton (2700,1020) in 1 s" \
    "$(has ' TEST_MAP trigger_camera frame=600 for=player[0-9]+ x=2700 y=1020 milliseconds=1000 ease_in=250 ease_out=250 result=moved$')"
moved="$(grep -a -E ' TEST_MAP trigger_camera frame=600 ' "${log}" | head -1 | cut -d' ' -f1)"
before="$( [[ -n "${moved}" ]] && awk -v t="${moved}" '$2 < t' "${OUT}/shots.txt" | wc -l | tr -d ' ' || echo 0)"
after="$( [[ -n "${moved}" ]] && awk -v t="${moved}" '$2 >= t + 2' "${OUT}/shots.txt" | wc -l | tr -d ' ' || echo 0)"
check "screenshots before the move (${before}) and 2 s after it (${after}), the move at ${moved:-none} s" \
    "$([[ "${before}" -ge 1 && "${after}" -ge 1 ]]; echo $?)"
echo "the move's screenshots (seconds since the start, the move at ${moved:-none} s):"
[[ -n "${moved}" ]] && awk -v t="${moved}" '$2 >= t - 1.5 && $2 <= t + 3' "${OUT}/shots.txt"

echo "corridors respawn window checks: ${fail} failed"
exit "${fail}"
