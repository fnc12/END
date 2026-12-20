#!/usr/bin/env bash
# Headless campaign smoke test (macOS and Linux): every Zero Hour campaign is played through in one game process per
# campaign, as a player goes through it (Common/CampaignTest.h, -campaignTest): each mission loads the way the campaign
# loads it, runs FRAMES logic frames, is won, its game data is cleared and the next mission loads into the same
# process. A campaign passes when every one of its missions loaded and ran all its frames ("CAMPAIGN_TEST ok").
# Added 07/12/2026 after the owner's Windows crash on loading the second mission of a campaign: no test ever loaded a
# campaign mission before.
#
# Usage:
#   ./scripts/qa/campaign/run-campaign-tests.sh <GeneralsXZH.app | END binary> [campaign ...]
#   (default campaigns: USA GLA China TRAINING; Campaign.ini of the Zero Hour data)
#
# Each mission prints a "CAMPAIGN_TEST mission ..." line (map, frames, objects, logic CRC, the process's memory);
# they are collected in logs/campaign-tests/missions.txt and the logic CRCs in logs/campaign-tests/crc.txt (one line
# per mission: the same build data and seed give the same CRC on every platform).
# Linux: with CAMPAIGN_DOCKER_IMAGE set, the runs go into that Docker image (as the replay tests do).
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# FRAMES per mission (default 300), SEED (default 1), DIFFICULTY (easy, normal, hard; default normal),
# PLAY_TIMEOUT seconds per campaign (default 1800). Logs: logs/campaign-tests/. Exit code: the failed campaigns.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 1 ]] || { echo "usage: $0 <GeneralsXZH.app | END binary> [campaign ...]" >&2; exit 100; }
GAME="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
shift
CAMPAIGNS=("$@")
(( ${#CAMPAIGNS[@]} > 0 )) || CAMPAIGNS=(USA GLA China TRAINING)
FRAMES="${FRAMES:-300}"
SEED="${SEED:-1}"
DIFFICULTY="${DIFFICULTY:-normal}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-1800}"
LOG_DIR="${PROJECT_ROOT}/logs/campaign-tests"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }

if [[ -n "${CAMPAIGN_DOCKER_IMAGE:-}" && -z "${CAMPAIGN_IN_DOCKER:-}" ]]; then
    work_root="${WORK_DIR:-${TMPDIR:-/tmp}}"
    mounts=()
    for d in "${PROJECT_ROOT}" "${ZH_DATA}" "${GEN_DATA}" "$(dirname "$(dirname "${GAME}")")" "${work_root}"; do
        [[ -d "${d}" ]] && mounts+=(-v "${d}:${d}")
    done
    exec docker run --rm --user "$(id -u):$(id -g)" --memory 8g --memory-swap 8g --cpus 4 --network none "${mounts[@]}" \
        -e CAMPAIGN_IN_DOCKER=1 -e HOME=/tmp -e WORK_DIR="${work_root}" \
        -e CNC_GENERALS_ZH_PATH="${ZH_DATA}" -e CNC_GENERALS_PATH="${GEN_DATA}" -e FRAMES="${FRAMES}" -e SEED="${SEED}" \
        -e DIFFICULTY="${DIFFICULTY}" -e PLAY_TIMEOUT="${TIMEOUT_SECONDS}" -w "${PROJECT_ROOT}" \
        "${CAMPAIGN_DOCKER_IMAGE}" "${PROJECT_ROOT}/scripts/qa/campaign/run-campaign-tests.sh" "${GAME}" "${CAMPAIGNS[@]}"
fi

WORK="$(mktemp -d "${WORK_DIR:-${TMPDIR:-/tmp}}/campaign-profile-XXXXXXXX")"
trap 'rm -rf "${WORK}"' EXIT
mkdir -p "${WORK}/user" "${WORK}/game" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}/missions.txt" "${LOG_DIR}/crc.txt"

if [[ -d "${GAME}" ]]; then
    # A macOS app: its launcher, a throwaway HOME (the user data folder is under it), no sound.
    [[ -x "${GAME}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${GAME}" >&2; exit 100; }
    run_campaign() {
        ( cd "${GAME}/Contents/MacOS" && \
          CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${WORK}/user" \
          "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio "$@" )
    }
else
    [[ -x "${GAME}" ]] || { echo "not an executable: ${GAME}" >&2; exit 100; }
    GAME_LIBS="$(dirname "${GAME}")"
    BUILD_ROOT="$(dirname "$(dirname "${GAME}")")"
    if [[ -f "${BUILD_ROOT}/CMakeCache.txt" ]]; then
        for d in "${BUILD_ROOT}" "${BUILD_ROOT}/_deps/sdl3-build" "${BUILD_ROOT}/_deps/sdl3_image-build" "${BUILD_ROOT}/_deps/dxvk-src/lib"; do
            [[ -d "${d}" ]] && GAME_LIBS="${GAME_LIBS}:${d}"
        done
    fi
    run_campaign() {
        ( cd "${WORK}/game" && \
          GENERALSX_USER_DATA_DIR="${WORK}/user" CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" \
          LD_LIBRARY_PATH="${GAME_LIBS}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}" \
          "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" "${GAME}" -headless -noaudio "$@" )
    }
fi

failed=0
for campaign in "${CAMPAIGNS[@]}"; do
    log="${LOG_DIR}/${campaign}.log"
    start=$(date +%s)
    run_campaign -campaignTest "${campaign}" -campaignTestFrames "${FRAMES}" -campaignTestSeed "${SEED}" \
        -campaignTestDifficulty "${DIFFICULTY}" > "${log}" 2>&1
    code=$?
    seconds=$(( $(date +%s) - start ))
    grep -a "^CAMPAIGN_TEST mission " "${log}" >> "${LOG_DIR}/missions.txt"
    grep -a "^CAMPAIGN_TEST mission .* crc=" "${log}" | sed -E 's/.* campaign=([^ ]+) mission=([0-9]+) name=([^ ]+) .* crc=([0-9A-F]+).*/\1 \2 \3 \4/' \
        >> "${LOG_DIR}/crc.txt"
    result="$(grep -a -m1 "^CAMPAIGN_TEST \(ok\|error\)" "${log}")"
    while IFS= read -r line; do
        echo "   ${line#CAMPAIGN_TEST mission }"
    done < <(grep -a "^CAMPAIGN_TEST mission " "${log}")
    if (( code == 0 )) && [[ "${result}" == "CAMPAIGN_TEST ok "* ]]; then
        echo "PASS  ${campaign}  (${seconds} s)  ${result#CAMPAIGN_TEST }"
    else
        failed=$((failed + 1))
        last="$(grep -a "CAMPAIGN_TEST start\|ERROR\|Assert\|crash\|Signal\|signal" "${log}" | tail -2 | tr '\n' ' ')"
        echo "FAIL  ${campaign}  (${seconds} s)  exit ${code}: ${result:-no result line; last: ${last}}"
    fi
done
echo "-- ${#CAMPAIGNS[@]} campaigns, ${failed} failed (logs: ${LOG_DIR})"
exit "${failed}"
