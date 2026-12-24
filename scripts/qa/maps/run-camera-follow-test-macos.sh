#!/usr/bin/env bash
# Headless test (macOS) of the follow key (F, MSG_META_TOGGLE_CAMERA_FOLLOW, GameClient/CameraFollow.h): the camera
# follows the selected unit and stops at the second press, and the game's logic is the same as without the key (the
# camera is the client's: no message of the key reaches the logic, the network or a replay).
#
# Usage:
#   ./scripts/qa/maps/run-camera-follow-test-macos.sh [GeneralsXZH.app or END.app]
#
# A test map from Tournament Desert (MapsZH.big; nothing of the game is written into the repository) with a named
# Ranger of the local player (camera-follow/objects.json), played headless (seed 1) twice: the Ranger selected at frame
# 20 and moved at frame 25 in both runs, and in the first one the follow key pressed at frame 10 (the unit the game
# selects at the start is selected), 30 and 90 (-testMapFollow). Checked:
#   - after the press at frame 10 the camera follows that first selected unit (not the Ranger);
#   - after the press at frame 30, the Ranger now selected, it follows the Ranger instead;
#   - after the press at frame 90 (the followed Ranger selected) it follows nothing;
#   - the logic CRC after the last frame is the same in both runs.
# Logs: logs/camera-follow/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=150
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/camera-follow"
LOG_DIR="${PROJECT_ROOT}/logs/camera-follow"
MAP=CameraFollowTest

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}/${MAP}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${USER_MAPS}/${MAP}/${MAP}.map" "${TEST_DIR}/objects.json" || exit 100

play() {  # log name, game arguments
    local log="${LOG_DIR}/$1.log"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      GENERALSX_USER_DATA_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "${MAP}" -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapAI 0 \
          -testMapSelect "FollowRanger,20" -testMapMove "1200,900,25" -testMapListObjects AmericaInfantryRanger \
          "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}

play follow -testMapFollow "10;30;90"
play plain
for log in follow plain; do
    grep -a -E "^TEST_MAP (select|move|follow_key|camera_follow|ok|error|logic_crc)" "${LOG_DIR}/${log}.log" | sed "s/^/  ${log}: /"
done

follow="$(cat "${LOG_DIR}/follow.log")"
plain="$(cat "${LOG_DIR}/plain.log")"
ranger="$(grep -a -m1 -E "^TEST_MAP list_object .*template=AmericaInfantryRanger" <<<"${follow}" | tr ' ' '\n' | sed -n 's/^id=//p')"

for lines_name in follow plain; do
    lines="${!lines_name}"
    check "${lines_name}: the map ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " <<<"${lines}"; echo $?)"
    check "${lines_name}: the Ranger was selected" "$(grep -a -q -E "^TEST_MAP select frame=20 count=1$" <<<"${lines}"; echo $?)"
done
check "follow: the key was pressed at frames 10, 30 and 90" \
    "$([[ "$(grep -a -c -E "^TEST_MAP follow_key frame=(10|30|90)$" <<<"${follow}")" == 3 ]]; echo $?)"
followed="$(grep -a -E "^TEST_MAP camera_follow " <<<"${follow}")"
first="$(grep -a -m1 -E "^TEST_MAP camera_follow frame=11 " <<<"${followed}" | sed -n 's/.* object=//p')"
check "follow: after the press at frame 10 the camera follows the unit selected at the start (id ${first:-none})" \
    "$([[ -n "${first}" && "${first}" != 0 && "${first}" != "${ranger}" ]]; echo $?)"
check "follow: after the press at frame 30 the camera follows the Ranger (id ${ranger:-none})" \
    "$([[ -n "${ranger}" ]] && grep -a -q -E "^TEST_MAP camera_follow frame=31 object=${ranger}$" <<<"${followed}"; echo $?)"
check "follow: after the press at frame 90 it follows nothing" \
    "$(grep -a -q -E "^TEST_MAP camera_follow frame=91 object=0$" <<<"${followed}"; echo $?)"
check "follow: the camera followed nothing else" "$([[ "$(wc -l <<<"${followed}" | tr -d ' ')" == 3 ]]; echo $?)"

crc_follow="$(grep -a -E "^TEST_MAP logic_crc " <<<"${follow}" | tail -1)"
crc_plain="$(grep -a -E "^TEST_MAP logic_crc " <<<"${plain}" | tail -1)"
check "the logic CRC with the follow key equals that without it (${crc_plain:-none})" \
    "$([[ -n "${crc_plain}" && "${crc_follow}" == "${crc_plain}" ]]; echo $?)"

echo "camera follow tests: ${fail} failed"
exit "${fail}"
