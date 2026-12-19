#!/usr/bin/env bash
# Headless test (macOS) of a map's own animation clips (END @feature fnc12 17/12/2026): an END map carries W3D animation
# files (map_files "art/w3d/<clip>.w3d", end_map::MapAssetFileName), the game finds them like its own files while the
# map is loaded (FileSystem::mountMapFiles) and not after (GameLogic::reset unmounts them), and a map.ini's ExtendModule
# adds a state that plays one to a stock unit's Draw module.
#
# Usage:
#   ./scripts/qa/maps/run-map-animation-tests-macos.sh [END.app or GeneralsXZH.app] [end-editor-cli]
#
# Two test maps from Tournament Desert (MapsZH.big; nothing of the game is written into the repository), both with
# map-animations/map.ini (the Ranger plays AIRngr_SKL.EndTestFall on USER_2) and map-animations/scripts.json (Rangers
# Faller and Stander; Faller gets USER_2 after 2 s), made into END maps by end-editor-cli --end-map:
#   - MapAnimationTest has the clip: art/w3d/endtestfall.w3d next to its .map, the game's Ranger death clip
#     (AIRNGR_DTA from Generals' W3D.big) under the name EndTestFall;
#   - MapAnimationControl has no clip.
# Each is played headless (seed 1, 150 frames) and then the other in the same process (-testMapThen: the game data
# cleared between them as leaving a game clears it), so each order is checked:
#   - with the clip: it is mounted, the animation is found (-testMapAnimations), Faller plays it and Stander does not,
#     and no "[W3D] animation ... not found" line names it;
#   - without it (after the map that had it, and before it): the animation is not found, Faller does not play it,
#     the files were unmounted when the first map was left;
#   - the logic CRC of each map is the same in both orders (a map's clips never reach the logic).
# Logs: logs/map-animations/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-/Applications/END.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=150
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/map-animations"
LOG_DIR="${PROJECT_ROOT}/logs/map-animations"
CLIP="AIRngr_SKL.EndTestFall"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}" "${LOG_DIR}" "${PROFILE}/source"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I "${TOOL}" --extract "${GEN_DATA}/W3D.big" 'Art\W3D\AIRNGR_DTA.W3D' "${PROFILE}/AIRNGR_DTA.W3D" \
    || { echo "could not read AIRNGR_DTA.W3D from W3D.big" >&2; exit 100; }

make_map() {  # name, with clip (yes/no)
    local source="${PROFILE}/source/$1"
    mkdir -p "${source}" "${USER_MAPS}/$1"
    python3 -I "${TOOL}" "${PROFILE}/stock.map" "${source}/$1.map" "${TEST_DIR}/scripts.json" || exit 100
    cp "${TEST_DIR}/map.ini" "${source}/map.ini"
    if [[ "$2" == yes ]]; then
        # The clip under a name of its own: only the animation header's name field changes (16 bytes at offset 4 of
        # its data, after the version), so no other tool is needed (scripts/tooling/w3d/clip.py also cuts frames).
        mkdir -p "${source}/art/w3d"
        python3 -I -c 'import struct, sys
data = bytearray(open(sys.argv[1], "rb").read())
kind, size = struct.unpack_from("<II", data, 0)
header, header_size = struct.unpack_from("<II", data, 8)
assert kind == 0x200 and header == 0x201, "not an uncompressed W3D animation"
data[20:36] = sys.argv[3].upper().encode("ascii").ljust(16, b"\0")
open(sys.argv[2], "wb").write(data)' "${PROFILE}/AIRNGR_DTA.W3D" "${source}/art/w3d/endtestfall.w3d" endtestfall || exit 100
    fi
    printf 'etg 1\n' > "${PROFILE}/empty.etg"
    "${CLI}" --end-map "${source}/$1.map" "${PROFILE}/empty.etg" "${USER_MAPS}/$1/$1.endmap" || exit 100
}
make_map MapAnimationTest yes
make_map MapAnimationControl no
python3 -I -c 'import sqlite3, sys
for path in sys.argv[1:]:
    names = [row[0] for row in sqlite3.connect("file:" + path + "?mode=ro", uri=True).execute("select name from map_files")]
    print("TEST_MAP map_files map=%s files=%s" % (path.rsplit("/", 1)[-1], ",".join(names)))' \
    "${USER_MAPS}/MapAnimationTest/MapAnimationTest.endmap" "${USER_MAPS}/MapAnimationControl/MapAnimationControl.endmap" \
    > "${LOG_DIR}/map-files.log"

play() {  # log name, first map, then map
    local log="${LOG_DIR}/$1.log"
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      GENERALSX_USER_DATA_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "${USER_MAPS}/$2/$2.endmap" -testMapThen "${USER_MAPS}/$3/$3.endmap" \
          -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapListObjects AmericaInfantryRanger \
          -testMapAnimations "${CLIP}" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}

# The lines of one map of a run: from its start to the next map's ("TEST_MAP then").
part() {  # log, 1 (first map) or 2 (the map after it)
    awk -v want="$2" 'BEGIN { part = 1 } /^TEST_MAP then map=/ { part = 2 } part == want' "$1"
}

check "MapAnimationTest.endmap carries art/w3d/endtestfall.w3d" \
    "$(grep -q '^TEST_MAP map_files map=MapAnimationTest.endmap files=.*art/w3d/endtestfall\.w3d' "${LOG_DIR}/map-files.log"; echo $?)"
check "MapAnimationControl.endmap carries no clip" \
    "$(! grep -q '^TEST_MAP map_files map=MapAnimationControl.endmap files=.*art/w3d' "${LOG_DIR}/map-files.log"; echo $?)"

with_clip() {  # log, part, order
    local lines
    lines="$(part "$1" "$2")"
    check "$3: the map with the clip ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " <<<"${lines}"; echo $?)"
    check "$3: its clip was mounted" "$(grep -a -q -F "[MapFiles] mounted 'art/w3d/endtestfall.w3d'" <<<"${lines}"; echo $?)"
    check "$3: ${CLIP} is found" "$(grep -a -q -E "^TEST_MAP animation name=${CLIP} found=yes frames=201$" <<<"${lines}"; echo $?)"
    check "$3: Faller plays the map's clip" \
        "$(grep -a -q -i -E "^TEST_MAP object_animation name=Faller .* animation=AIRNGR_SKL\.ENDTESTFALL$" <<<"${lines}"; echo $?)"
    check "$3: Stander plays a stock animation" \
        "$(grep -a -q -i -E "^TEST_MAP object_animation name=Stander .* animation=AIRNGR_SKL\.AIRNGR_" <<<"${lines}"; echo $?)"
    check "$3: no 'not found' for the clip" "$(! grep -a -q -i "\[W3D\] animation 'airngr_skl.endtestfall' not found" <<<"${lines}"; echo $?)"
}

without_clip() {  # log, part, order
    local lines
    lines="$(part "$1" "$2")"
    check "$3: the map without the clip ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " <<<"${lines}"; echo $?)"
    check "$3: no clip mounted" "$(! grep -a -q -F "[MapFiles] mounted" <<<"${lines}"; echo $?)"
    check "$3: ${CLIP} is not found" "$(grep -a -q -E "^TEST_MAP animation name=${CLIP} found=no frames=-1$" <<<"${lines}"; echo $?)"
    check "$3: Faller does not play it" \
        "$(! grep -a -q -i -E "^TEST_MAP object_animation name=Faller .* animation=AIRNGR_SKL\.ENDTESTFALL$" <<<"${lines}"; echo $?)"
}

play clip-then-control MapAnimationTest MapAnimationControl
log="${LOG_DIR}/clip-then-control.log"
grep -a -E "^TEST_MAP (then|animation|object_animation|ok|error|logic_crc)|^\[MapFiles\]|^\[W3D\] animation 'airngr_skl.endtestfall'" "${log}" \
    | sed 's/^/  clip-then-control: /'
with_clip "${log}" 1 "clip first"
check "clip first: the files were unmounted when the map was left" "$(grep -a -q -F "[MapFiles] unmounted" "${log}"; echo $?)"
without_clip "${log}" 2 "control after"

play control-then-clip MapAnimationControl MapAnimationTest
log="${LOG_DIR}/control-then-clip.log"
grep -a -E "^TEST_MAP (then|animation|object_animation|ok|error|logic_crc)|^\[MapFiles\]|^\[W3D\] animation 'airngr_skl.endtestfall'" "${log}" \
    | sed 's/^/  control-then-clip: /'
without_clip "${log}" 1 "control first"
with_clip "${log}" 2 "clip after"

crc() {  # log, part
    part "$1" "$2" | grep -a -E "^TEST_MAP logic_crc " | tail -1
}
first_test="$(crc "${LOG_DIR}/clip-then-control.log" 1)"
first_control="$(crc "${LOG_DIR}/control-then-clip.log" 1)"
check "the logic CRC of the map with the clip is the same in both orders (${first_test})" \
    "$([[ -n "${first_test}" && "${first_test}" == "$(crc "${LOG_DIR}/control-then-clip.log" 2)" ]]; echo $?)"
check "the logic CRC of the map without it is the same in both orders (${first_control})" \
    "$([[ -n "${first_control}" && "${first_control}" == "$(crc "${LOG_DIR}/clip-then-control.log" 2)" ]]; echo $?)"
check "the clip does not change the logic: both maps have the same CRC" \
    "$([[ -n "${first_test}" && "${first_test}" == "${first_control}" ]]; echo $?)"

echo "failed checks: ${fail}"
exit "${fail}"
