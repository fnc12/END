#!/usr/bin/env bash
# The campaign stall test (Linux): the first mission of each Zero Hour campaign runs headless at the game's speed
# (-testMapRealTime) with the frame hitch log on (-frameHitchLog, Common/FrameHitchLog.h), and
# check_frame_hitches.py fails when the game's own frames stall again and again (a timer that blocks the main
# thread, as the owner's "it hitches every 10-15 seconds" report of 07/12/2026 suspected).
#
#   ./scripts/qa/smoke/run-campaign-hitch-test-linux.sh <END binary> [map ...]
#
# Default maps: Maps\MD_USA01\MD_USA01.map, Maps\MD_CHI01\MD_CHI01.map, Maps\MD_GLA01\MD_GLA01.map (from the game's
# MapsZH.big). Options (environment): HITCH_FRAMES (default 2700: 90 seconds of game per map), HITCH_MS (the
# threshold, default 100), HITCH_MAX (hitches allowed per map after the load, default 2), WORK_DIR,
# HITCH_DOCKER_IMAGE=<image> (run inside that image, as run-replay-tests-linux.sh does with REPLAY_DOCKER_IMAGE).
# Game data: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH, else ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals.
# Headless means no drawing and no audio: this covers the logic, the scripts and what runs on the main loop's
# timers without a window, not the renderer or the sound device. Logs: logs/hitch-tests/<map>.log and
# <map>.FrameHitches.log. Exit code: the number of failed maps.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 1 ]] || { echo "usage: $0 <END binary> [map ...]" >&2; exit 100; }
GAME="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
[[ -x "${GAME}" ]] || { echo "not an executable: $1" >&2; exit 100; }
shift
MAPS=("$@")
(( ${#MAPS[@]} > 0 )) || MAPS=('Maps\MD_USA01\MD_USA01.map' 'Maps\MD_CHI01\MD_CHI01.map' 'Maps\MD_GLA01\MD_GLA01.map')
LOG_DIR="${PROJECT_ROOT}/logs/hitch-tests"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }

if [[ -n "${HITCH_DOCKER_IMAGE:-}" && -z "${HITCH_IN_DOCKER:-}" ]]; then
    work_root="${WORK_DIR:-${TMPDIR:-/tmp}}"
    mounts=()
    for d in "${PROJECT_ROOT}" "${ZH_DATA}" "${GEN_DATA}" "$(dirname "${GAME}")" "${work_root}"; do
        [[ -d "${d}" ]] && mounts+=(-v "${d}:${d}")
    done
    exec docker run --rm --user "$(id -u):$(id -g)" --memory 8g --memory-swap 8g --cpus 4 --network none "${mounts[@]}" \
        -e HITCH_IN_DOCKER=1 -e HOME=/tmp -e WORK_DIR="${work_root}" \
        -e CNC_GENERALS_ZH_PATH="${ZH_DATA}" -e CNC_GENERALS_PATH="${GEN_DATA}" \
        -e HITCH_FRAMES="${HITCH_FRAMES:-}" -e HITCH_MS="${HITCH_MS:-}" -e HITCH_MAX="${HITCH_MAX:-}" -w "${PROJECT_ROOT}" \
        "${HITCH_DOCKER_IMAGE}" "${PROJECT_ROOT}/scripts/qa/smoke/run-campaign-hitch-test-linux.sh" "${GAME}" "${MAPS[@]}"
fi

FRAMES="${HITCH_FRAMES:-2700}"
THRESHOLD="${HITCH_MS:-100}"
MAX_HITCHES="${HITCH_MAX:-2}"
WORK="$(mktemp -d "${WORK_DIR:-${TMPDIR:-/tmp}}/hitch-profile-XXXXXXXX")"
trap 'rm -rf "${WORK}"' EXIT
GAME_DIR="${WORK}/game"
mkdir -p "${GAME_DIR}/Data/Scripts" "${LOG_DIR}"
for loose in SkirmishScripts.scb MultiplayerScripts.scb Scripts.ini; do
    [[ -f "${ZH_DATA}/Data/Scripts/${loose}" ]] && cp "${ZH_DATA}/Data/Scripts/${loose}" "${GAME_DIR}/Data/Scripts/"
done
# Shared libraries: next to the binary, or in the CMake build tree (as run-replay-tests-linux.sh finds them).
GAME_LIBS="$(dirname "${GAME}")"
BUILD_ROOT="$(dirname "$(dirname "${GAME}")")"
if [[ -f "${BUILD_ROOT}/CMakeCache.txt" ]]; then
    for d in "${BUILD_ROOT}" "${BUILD_ROOT}/_deps/sdl3-build" "${BUILD_ROOT}/_deps/sdl3_image-build" "${BUILD_ROOT}/_deps/dxvk-src/lib"; do
        [[ -d "${d}" ]] && GAME_LIBS="${GAME_LIBS}:${d}"
    done
fi

failed=0
for map in "${MAPS[@]}"; do
    name="$(basename "${map//\\//}" .map)"
    user_data="${WORK}/user-${name}"
    mkdir -p "${user_data}"
    log="${LOG_DIR}/${name}.log"
    ( cd "${GAME_DIR}" && \
      GENERALSX_USER_DATA_DIR="${user_data}/" CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" \
      LD_LIBRARY_PATH="${GAME_LIBS}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" $(( FRAMES / 30 + 300 )) "${GAME}" -headless -noaudio -frameHitchLog "${THRESHOLD}" \
        -testMap "${map}" -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapRealTime ) > "${log}" 2>&1
    code=$?
    cp "${user_data}/FrameHitches.log" "${LOG_DIR}/${name}.FrameHitches.log" 2>/dev/null
    if (( code != 0 )) || ! grep -aq "^TEST_MAP ok" "${log}"; then
        echo "FAIL ${name}: the game exited ${code} without TEST_MAP ok (log: ${log})"
        failed=$(( failed + 1 ))
        continue
    fi
    if python3 -I "${PROJECT_ROOT}/scripts/qa/smoke/check_frame_hitches.py" "${LOG_DIR}/${name}.FrameHitches.log" \
        --max-hitches "${MAX_HITCHES}" | sed "s/^/${name}: /"; [[ ${PIPESTATUS[0]} -eq 0 ]]; then
        echo "PASS ${name}"
    else
        echo "FAIL ${name}"
        failed=$(( failed + 1 ))
    fi
done
echo "campaign hitch test: $(( ${#MAPS[@]} - failed )) of ${#MAPS[@]} maps passed"
exit "${failed}"
