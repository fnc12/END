#!/usr/bin/env bash
# Headless test (macOS): the game keeps the replays of the last 10 matches (GeneralsMD Common/AutoReplayKeeper.h).
# EA keeps one replay, "Last Replay" (Replays/00000000.rep), and each new match overwrites it; the game now also keeps
# a copy of each finished replay as "Auto <yyyy-mm-dd hh-mm-ss> <map>.rep" and deletes the oldest auto replays beyond 10.
#
#   ./scripts/qa/replays/run-keep-last-replays-test-macos.sh [GeneralsXZH.app]
#
# Plays MATCHES (default 12) short skirmishes on Tournament Desert (-testMap, seeds 1..MATCHES) in one throwaway
# profile that also holds two replays saved by a name (3cors.rep, pig.rep). Checks after each match: one new auto
# replay, the same bytes as Last Replay, at most 10 auto replays. At the end: exactly the 10 newest auto replays are
# left, the named replays are unchanged, and each auto replay plays back headless with its CRCs compared and equal
# (as run-replay-tests-macos.sh counts a pass). Logs: logs/keep-last-replays/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# MATCHES, FRAMES (default 300: three CRC checks), PLAY_TIMEOUT seconds (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
MATCHES="${MATCHES:-12}"
FRAMES="${FRAMES:-300}"
KEPT=10
LOG_DIR="${PROJECT_ROOT}/logs/keep-last-replays"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_DATA="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH"
REPLAYS="${USER_DATA}/Replays"
mkdir -p "${REPLAYS}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}"/*.txt

fail=0
check() {  # condition message
    if eval "$1"; then
        echo "PASS  $2"
    else
        echo "FAIL  $2"
        fail=$((fail + 1))
    fi
}
game() {  # log name, game arguments
    local log="${LOG_DIR}/$1.log"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" GENERALSX_USER_DATA_DIR="${USER_DATA}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}
autoReplays() {  # the auto replays, oldest first (their names sort by the match's start)
    ( cd "${REPLAYS}" && ls -1 | grep -E '^Auto [0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}-[0-9]{2}-[0-9]{2}( .+)?\.rep$' | sort )
}

made=()
for ((match = 1; match <= MATCHES; match++)); do
    before="$(autoReplays)"
    game "match${match}" -testMap 'Maps\Tournament Desert\Tournament Desert.map' -testMapFrames "${FRAMES}" \
        -testMapSeed "${match}" -testMapAI 1
    after="$(autoReplays)"
    new="$(comm -13 <(echo "${before}") <(echo "${after}") | grep -v '^$')"
    count="$(echo "${after}" | grep -c .)"
    check '[[ "$(echo "${new}" | grep -c .)" == 1 ]] && grep -a -q "TEST_MAP ok" "${LOG_DIR}/match${match}.log"' \
        "match ${match}: one new auto replay (${new:-none}), ${count} auto replays"
    check '[[ -n "${new}" ]] && cmp -s "${REPLAYS}/${new}" "${REPLAYS}/00000000.rep"' "match ${match}: the auto replay is Last Replay's bytes"
    check '(( count <= KEPT ))' "match ${match}: at most ${KEPT} auto replays"
    made+=("${new}")
    if (( match == 1 )); then
        # Replays the player saved by a name, from the first match: never deleted, never changed.
        cp "${REPLAYS}/00000000.rep" "${REPLAYS}/3cors.rep"
        cp "${REPLAYS}/00000000.rep" "${REPLAYS}/pig.rep"
        shasum "${REPLAYS}/3cors.rep" "${REPLAYS}/pig.rep" > "${PROFILE}/named.sha"
    fi
    sleep 1  # each match starts in a second of its own (a same-second start gets a numbered name, also tested)
done

ls -la "${REPLAYS}" | tee "${LOG_DIR}/replays-folder.txt"
left="$(autoReplays)"
expected="$(printf '%s\n' "${made[@]}" | tail -n "${KEPT}" | sort)"
wanted=$(( MATCHES < KEPT ? MATCHES : KEPT ))
check '[[ "$(echo "${left}" | grep -c .)" == "${wanted}" && "${left}" == "${expected}" ]]' \
    "the Replays folder keeps exactly the ${wanted} newest auto replays"
check 'shasum -c -s "${PROFILE}/named.sha"' "the replays saved by a name (3cors.rep, pig.rep) are unchanged"
check '[[ -n "${left}" ]] && cmp -s "${REPLAYS}/00000000.rep" "${REPLAYS}/$(echo "${left}" | tail -n 1)"' \
    "Last Replay is the newest match"

index=0
while IFS= read -r replay; do
    [[ -n "${replay}" ]] || continue
    index=$((index + 1))
    log="${LOG_DIR}/play${index}.log"
    game "play${index}" -replay "${REPLAYS}/${replay}"
    compares=$(grep -a -c "REPLAY_CRC_COMPARE" "${log}")
    mismatches=$(grep -a -c "REPLAY_CRC_COMPARE.* MISMATCH" "${log}")
    check 'grep -q "^exit 0$" "${log}" && (( compares > 0 && mismatches == 0 ))' \
        "plays back: ${replay} (${compares} CRC compares, ${mismatches} mismatched)"
done <<< "${left}"

echo "failed checks: ${fail}"
exit "${fail}"
