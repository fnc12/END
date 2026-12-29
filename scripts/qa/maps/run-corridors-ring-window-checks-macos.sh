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
# The hospitals' healing rings of the map Corridors (map.ini: a RadiusDecalUpdate's decal all the time) in a window:
# what the headless tests (run-corridors-map-tests-macos.sh) cannot see, because headless nothing is drawn and the
# client does not mark what the shroud hides. The owner's playtest of 29.12.2026: the enemy hospital's ring was seen
# through the shroud. A decal of its own (EA's radius decals are the cursor's and a delivery's target) is drawn
# whatever the shroud is; EA hides an object's decals while the local player does not see the object
# (W3DModelDraw::setFullyObscuredByShroud), and the ring now follows its hospital the same way.
#
#   ./scripts/qa/maps/run-corridors-ring-window-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# The human on America's team (team 1, start 1) against two computer players, windowed at the given size (default
# 1920 1080), the camera held over his team's hospital (x 150, where Burton enters: seen) and then over the enemy's at
# the other end of the map (x 2850: under his shroud), the game's screenshot at each (<out dir>/ring-1.png, ring-2.png).
# Checked, by the ring's light green (Color R:96 G:255 B:96) in the middle of each screenshot:
#   - the ring of the hospital he sees is drawn;
#   - the ring of the hospital under his shroud is not (before: a green ring on the black shroud).
# The game takes the screen, so only on a machine nobody uses (the gui-sandbox VM:
#   MENU_CHECKS=../maps/run-corridors-ring-window-checks-macos.sh MENU_CHECKS_DATA=<map folder>
#   ./scripts/qa/menus/run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1920 1080"),
# never on someone's desktop and never in the CI. The map: MENU_CHECKS_DATA, a folder with Corridors/Corridors.endmap,
# made on the Mac by corridors/build_corridors_map.py (CORRIDORS_RING_MAP_ONLY=<folder> <end-editor-cli> runs it).
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MAP=Corridors
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }

if [[ -n "${CORRIDORS_RING_MAP_ONLY:-}" ]]; then
    CLI="${1:?usage: CORRIDORS_RING_MAP_ONLY=<folder> run-corridors-ring-window-checks-macos.sh <end-editor-cli>}"
    GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
    python3 -I "${HERE}/corridors/build_corridors_map.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${CORRIDORS_RING_MAP_ONLY}"
    exit $?
fi

APP="${1:?usage: run-corridors-ring-window-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-corridors-ring-window-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-240}"
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${MENU_CHECKS_DATA:-}/${MAP}/${MAP}.endmap" ]] || { echo "no ${MAP}/${MAP}.endmap in '${MENU_CHECKS_DATA:-}'" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
USER_DATA="${WORK}/user"
mkdir -p "${USER_DATA}/Maps"
cp -R "${MENU_CHECKS_DATA}/${MAP}" "${USER_DATA}/Maps/"
printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${USER_DATA}/Options.ini"

# The camera over each hospital in turn (put back on its point every few frames: a windowed game in a VM may scroll by
# itself), the screenshot in the middle of each stay, then the game quits (a windowed test map does not end by itself).
FIRST_FRAME=90
STEP_FRAMES=150
HOLD_FRAMES=5
POINTS=("150,1020" "2850,1020")
cameras=""
index=0
for point in "${POINTS[@]}"; do
    for ((frame = 0; frame < STEP_FRAMES; frame += HOLD_FRAMES)); do
        cameras+="${cameras:+;}${point},$((FIRST_FRAME + index * STEP_FRAMES + frame))"
    done
    index=$((index + 1))
done
clicks="@game,2;@screenshot,$(awk "BEGIN {print ${FIRST_FRAME} / 30 + ${STEP_FRAMES} / 60 + 2}")"
clicks+=";@screenshot,$(awk "BEGIN {print ${STEP_FRAMES} / 30}")"
clicks+=";@quit,$((STEP_FRAMES / 30 + 6))"
LOG="${OUT}/ring.log"
( cd "${APP}/Contents/MacOS" &&
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${USER_DATA}" ./run.sh -win -noaudio \
        -testMap "${USER_DATA}/Maps/${MAP}/${MAP}.endmap" -testMapFaction FactionAmerica -testMapTeam 1 -testMapAI 2 \
        -testMapAIFaction 'FactionAmerica;FactionChina' -testMapAIStart '1;2' -testMapAITeam '1;2' -testMapSeed 1 \
        -testMapCameraAt "${cameras}" -shellClicks "${clicks}" ) > "${LOG}" 2>&1 &
GAME=$!
for _ in $(seq 1 "${TIMEOUT_SECONDS}"); do
    kill -0 "${GAME}" 2> /dev/null || break
    sleep 1
done
pkill -P "${GAME}" 2> /dev/null
kill "${GAME}" 2> /dev/null
wait "${GAME}" 2> /dev/null
rm -f "${OUT}"/ring-*.png
shot=0
while IFS= read -r screenshot; do
    shot=$((shot + 1))
    mv "${screenshot}" "${OUT}/ring-${shot}.png"
done < <(find "${USER_DATA}" -name '*sshot_*.png' | sort)

# The ring's pixels in the middle of a screenshot (where the camera's point is): light green, its green well above its
# red and blue. A PNG of the game (8 bits, RGB or RGBA, not interlaced) read with Python's own zlib.
ringPixels() {  # ringPixels <png>: how many
    python3 -I - "$1" <<'EOF'
import struct, sys, zlib
data = open(sys.argv[1], "rb").read()
position, chunks, width, height, kind = 8, [], 0, 0, 0
while position < len(data):
    length, name = struct.unpack(">I4s", data[position:position + 8])
    body = data[position + 8:position + 8 + length]
    if name == b"IHDR":
        width, height, depth, kind = struct.unpack(">IIBB", body[:10])
    elif name == b"IDAT":
        chunks.append(body)
    position += 12 + length
channels = {2: 3, 6: 4}[kind]
raw = zlib.decompress(b"".join(chunks))
stride = width * channels
rows, previous, offset = [], bytearray(stride), 0
for _ in range(height):
    kind_of_filter = raw[offset]
    row = bytearray(raw[offset + 1:offset + 1 + stride])
    offset += 1 + stride
    for i in range(stride):
        left = row[i - channels] if i >= channels else 0
        up = previous[i]
        corner = previous[i - channels] if i >= channels else 0
        if kind_of_filter == 1:
            row[i] = (row[i] + left) & 255
        elif kind_of_filter == 2:
            row[i] = (row[i] + up) & 255
        elif kind_of_filter == 3:
            row[i] = (row[i] + (left + up) // 2) & 255
        elif kind_of_filter == 4:
            guess = left + up - corner
            distances = (abs(guess - left), abs(guess - up), abs(guess - corner))
            row[i] = (row[i] + (left, up, corner)[distances.index(min(distances))]) & 255
    rows.append(row)
    previous = row
count = 0
for y in range(height // 4, height * 3 // 4):
    row = rows[y]
    for x in range(width // 4, width * 3 // 4):
        red, green, blue = row[x * channels], row[x * channels + 1], row[x * channels + 2]
        if green >= 80 and green >= red * 1.5 and green >= blue * 1.5:
            count += 1
print(count)
EOF
}

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
check "the game took a screenshot at each hospital (${shot})" "$([[ "${shot}" == 2 ]]; echo $?)"
seen="$( [[ -f "${OUT}/ring-1.png" ]] && ringPixels "${OUT}/ring-1.png" || echo 0)"
shrouded="$( [[ -f "${OUT}/ring-2.png" ]] && ringPixels "${OUT}/ring-2.png" || echo 0)"
check "the ring of the hospital the human sees is drawn (${seen} light green pixels)" \
    "$([[ "${seen}" -ge 2000 ]]; echo $?)"
check "the ring of the hospital under his shroud is not drawn (${shrouded} light green pixels)" \
    "$([[ "${shrouded}" -lt 200 ]]; echo $?)"

echo "corridors ring window checks: ${fail} failed"
exit "${fail}"
