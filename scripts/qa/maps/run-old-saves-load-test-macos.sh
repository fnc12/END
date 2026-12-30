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
# Headless test (macOS): the save games of every END release still load in this build and the game goes on.
#
# Usage:
#   ./scripts/qa/maps/run-old-saves-load-test-macos.sh [GeneralsXZH.app or END.app]
#
# The rule since 11/12/2026: saves keep working across all later engine versions (each release's save format changes
# get a migration, a save carries its own map copy). Tests/saves/saves.json lists one save per release (and saves
# of things a release had first, such as END triggers that wait), made by that release's published macOS build at
# a frame of the middle of a game with a hard computer player (units moving and fighting, production queues,
# upgrades), gzip-compressed. For each save:
#   - this build starts Tournament Desert (MapsZH.big), loads the save at frame 30 (-testMapLoadFile) and plays on;
#     the profile's user Maps folder is empty: a save of a user map (Corridors) loads from the map it carries, never
#     needing the map installed (until 30/12/2026 the Corridors save failed so: a load took the map's slot rules from
#     the installed map of that name, MapCache, and without it, or with another map of that name, started the game
#     with other slots than the saved game had; GameStartMapSlotRows);
#   - the load succeeds, the save names the release that made it (end_version) and the logic CRC right after the
#     load is the listed one: the CRC the saving release itself got when it loaded its own save (the same game state;
#     a release before the AI groups were saved gets back what it saved, not more);
#   - the game then runs the listed number of frames after the save's frame and the game reports them.
# When a change of the game logic or of the CRC itself changes the CRC right after a load on purpose, the listed CRC
# is updated in the same pull request with the reason; a load that fails is never fixed by editing the list.
# Logs: logs/old-saves-load/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
SAVES="${PROJECT_ROOT}/Tests/saves"
LOG_DIR="${PROJECT_ROOT}/logs/old-saves-load"
LOAD_MAP='Maps\Tournament Desert\Tournament Desert.map'

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${SAVES}/saves.json" ]] || { echo "no ${SAVES}/saves.json" >&2; exit 100; }

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
mkdir -p "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then
        echo "PASS  $1"
    else
        echo "FAIL  $1"
        fail=$((fail + 1))
    fi
}
has() {  # log, extended regular expression
    grep -a -q -E "$2" "$1"
    echo $?
}

# One line per save: file, release, its commit, save frame, CRC after the load, frames to play after the save's frame.
entries="$(python3 -I -c '
import json, sys
for entry in json.load(open(sys.argv[1], encoding="utf-8")):
    print("\t".join(str(entry[key]) for key in ("file", "madeBy", "commit", "saveFrame", "crcAfterLoad", "framesAfterLoad")))
' "${SAVES}/saves.json")" || { echo "cannot read ${SAVES}/saves.json" >&2; exit 100; }
[[ -n "${entries}" ]] || { echo "${SAVES}/saves.json lists no save" >&2; exit 100; }

while IFS=$'\t' read -r file madeBy commit saveFrame crcAfterLoad framesAfterLoad; do
    name="${file%.sav.gz}"
    home="${WORK}/home-${name}"
    mkdir -p "${home}/user/Save"
    gunzip -c "${SAVES}/${file}" > "${home}/user/Save/Old.sav" || { check "${name}: the save unpacks" 1; continue; }
    log="${LOG_DIR}/${name}.log"
    endFrame=$((saveFrame + framesAfterLoad))
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${home}" GENERALSX_USER_DATA_DIR="${home}/user" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${LOAD_MAP}" \
          -testMapSeed 1 -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 1 -testMapFrames "${endFrame}" \
          -testMapSaveFrame 30 -testMapLoadFile Old.sav ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^TEST_MAP (save_load|error)|^Cannot load|^exit " "${log}" | cut -c1-220 | sed "s/^/  ${name}: /"
    check "${name}: the save of ${madeBy} (${commit}) loads at its frame ${saveFrame} and names its build" \
        "$(has "${log}" "^TEST_MAP save_load frame=30 loaded_frame=${saveFrame} .* end_version='${madeBy} \\(${commit}\\)'")"
    check "${name}: the logic CRC right after the load is ${crcAfterLoad}" \
        "$(has "${log}" "^TEST_MAP save_load frame=30 loaded_frame=${saveFrame} crc_before=[0-9A-F]{8} crc_after=${crcAfterLoad} ")"
    check "${name}: the game goes on to frame ${endFrame}" \
        "$(has "${log}" "^TEST_MAP logic_crc frame=${endFrame} crc=[0-9A-F]{8}$")"
done <<< "${entries}"

echo "-- ${fail} failed"
exit "${fail}"
