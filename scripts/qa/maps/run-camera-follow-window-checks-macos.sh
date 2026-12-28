#!/usr/bin/env bash
# The follow key (F, GameClient/CameraFollow.h) in a window: what the headless check (run-camera-follow-test-macos.sh)
# cannot see, because headless nothing is drawn. The tactical view's draw (W3DView::draw) left the followed unit out of
# its filter pass by hiding it, and a hidden unit is deselected: the first drawn frame after F deselected the unit and
# the follow ended (the owner's playtest of 28.12.2026, Colonel Burton on Corridors: "the camera moves a little and the
# selection is gone").
#
#   ./scripts/qa/maps/run-camera-follow-window-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# Tournament Desert with a named Colonel Burton of the local player (camera-follow/objects.json), windowed at the given
# size (default 1920 1080): Burton selected at frame 60 and sent east at frame 90, F pressed at frame 300 and 750
# (-testMapFollow: the raw key through the message stream), the cursor on the command bar first (at an edge of the
# window it scrolls the camera, and a scroll of the player's own ends a follow), the game's screenshots meanwhile
# (<out dir>/follow-*.png). Checked:
#   - after the press at frame 300 the camera follows Burton;
#   - Burton stays selected and followed until the press at frame 750 stops the follow.
# The game takes the screen, so only on a machine nobody uses (the gui-sandbox VM:
#   MENU_CHECKS=../maps/run-camera-follow-window-checks-macos.sh MENU_CHECKS_DATA=<map folder>
#   ./scripts/qa/menus/run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1920 1080"),
# never on someone's desktop and never in the CI. The map: MENU_CHECKS_DATA (a folder with CameraFollowTest/, made by
# this script on the Mac with CAMERA_FOLLOW_MAP_ONLY=<folder>), else made here from MapsZH.big with the repository's
# add_map_scripts.py. Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed
# checks.
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MAP=CameraFollowTest
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }

makeMap() {  # makeMap <maps folder>: the test map from Tournament Desert (MapsZH.big)
    local stock
    stock="$(mktemp)"
    mkdir -p "$1/${MAP}"
    python3 -I "${HERE}/add_map_scripts.py" --extract "${ZH_DATA}/MapsZH.big" \
        'Maps\Tournament Desert\Tournament Desert.map' "${stock}" > /dev/null &&
        python3 -I "${HERE}/add_map_scripts.py" "${stock}" "$1/${MAP}/${MAP}.map" "${HERE}/camera-follow/objects.json" > /dev/null
    local result=$?
    rm -f "${stock}"
    return "${result}"
}

if [[ -n "${CAMERA_FOLLOW_MAP_ONLY:-}" ]]; then
    makeMap "${CAMERA_FOLLOW_MAP_ONLY}" || { echo "could not make the test map" >&2; exit 100; }
    exit 0
fi

APP="${1:?usage: run-camera-follow-window-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-camera-follow-window-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-180}"
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
USER_DATA="${WORK}/user"
mkdir -p "${USER_DATA}/Maps"
if [[ -n "${MENU_CHECKS_DATA:-}" ]]; then
    cp -R "${MENU_CHECKS_DATA}/${MAP}" "${USER_DATA}/Maps/" || { echo "no ${MAP} in ${MENU_CHECKS_DATA}" >&2; exit 100; }
else
    makeMap "${USER_DATA}/Maps" || { echo "could not make the test map" >&2; exit 100; }
fi
printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" > "${USER_DATA}/Options.ini"

# The cursor on the command bar (several times: the first ones may come before the map is up), then a screenshot every
# 3 seconds, then the game quits (a windowed test map does not end at -testMapFrames by itself).
HOVER="@hover:ControlBar.wnd:ControlBarParent"
CLICKS="${HOVER},2;${HOVER},2;${HOVER},2;${HOVER},2"
for _ in $(seq 1 10); do
    CLICKS="${CLICKS};@screenshot,3"
done
CLICKS="${CLICKS};@quit,2"
LOG="${OUT}/follow.log"
( cd "${APP}/Contents/MacOS" &&
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${USER_DATA}" ./run.sh -win -noaudio \
        -testMap "${MAP}" -testMapFrames 3000 -testMapSeed 1 -testMapAI 0 -testMapSelect "FollowBurton,60" \
        -testMapMove "1400,700,90" -testMapFollow "300;750" -shellClicks "${CLICKS}" ) > "${LOG}" 2>&1 &
GAME=$!
for _ in $(seq 1 "${TIMEOUT_SECONDS}"); do
    kill -0 "${GAME}" 2> /dev/null || break
    sleep 1
done
pkill -P "${GAME}" 2> /dev/null
kill "${GAME}" 2> /dev/null
wait "${GAME}" 2> /dev/null
shot=1
for screenshot in "${USER_DATA}"/Screenshots*.png; do
    [[ -f "${screenshot}" ]] || continue
    cp "${screenshot}" "${OUT}/follow-$(printf %02d "${shot}").png"
    shot=$((shot + 1))
done

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
grep -a -E "^TEST_MAP (select|move|follow_key|follow_selection|camera_follow)" "${LOG}" | sed "s/^/  /"
burton="$(grep -a -m1 -E "^TEST_MAP follow_selection frame=60 count=1 " "${LOG}" | sed -n 's/.* first=//p')"
followed="$(grep -a -E "^TEST_MAP camera_follow " "${LOG}")"
check "Burton was selected (id ${burton:-none})" "$([[ -n "${burton}" && "${burton}" != 0 ]]; echo $?)"
check "F was pressed at frames 300 and 750" \
    "$([[ "$(grep -a -c -E "^TEST_MAP follow_key frame=(300|750)$" "${LOG}")" == 2 ]]; echo $?)"
check "after the press at frame 300 the camera follows Burton" \
    "$(grep -a -q -E "^TEST_MAP camera_follow frame=301 object=${burton:-none}$" <<<"${followed}"; echo $?)"
check "Burton stays selected" "$(! grep -a -q -E "^TEST_MAP follow_selection frame=[0-9]+ count=0 " "${LOG}"; echo $?)"
check "the camera follows him until the press at frame 750 stops it" \
    "$([[ "$(sed -n 2p <<<"${followed}")" == "TEST_MAP camera_follow frame=751 object=0" ]]; echo $?)"
check "the game took its screenshots" "$([[ "${shot}" -gt 5 ]]; echo $?)"

echo "camera follow window checks: ${fail} failed"
exit "${fail}"
