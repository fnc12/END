#!/usr/bin/env bash
# Headless test (macOS): wait(seconds) of the END triggers (END-SANDWORM-PLAN.md 5.5), also with a save and a load
# while a run waits.
#
# Usage:
#   ./scripts/qa/maps/run-end-trigger-wait-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# The map is built at run time in a throwaway profile's user Maps folder from a stock map of the game's MapsZH.big
# (Tournament Desert; nothing from the game is written into the repository): the trigger set end-trigger-waits/waits.etg
# turned into an .endmap by `end-editor-cli --end-map`. At the map's start (frame 0) three triggers wait:
#   - "Short wait" 1.5 s: it resumes in the END trigger pass of frame 45 (Short = 2);
#   - "Long wait" 10 s, the fixed variable Pause: it resumes at frame 300, after "Clock" (every second) ran in that
#     pass, so SeenTicks = 10;
#   - "Still waiting" 100 s: still waiting when the game ends at frame 330 (a TEST_MAP suspended_run line, resume
#     frame 3000), so Short stays 2.
# A -headless game prints a TEST_MAP trigger_resumed line for every run the pass resumes.
# The same with -testMapSaveFrame 200: saved and loaded while "Long wait" and "Still waiting" wait (the save's
# suspended_run records); the logic CRC is the same after the load (the runs that wait are in it), and the run resumes
# at frame 300 the same.
# Logs: logs/end-trigger-waits/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds per run (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=330
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/end-trigger-waits"
LOG_DIR="${PROJECT_ROOT}/logs/end-trigger-waits"
MAP=EndTriggerWaits

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}/${MAP}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
"${CLI}" --end-map "${PROFILE}/stock.map" "${TEST_DIR}/waits.etg" "${USER_MAPS}/${MAP}/${MAP}.endmap" || exit 100

play() {  # log name, extra arguments...
    local name="$1" log="${LOG_DIR}/$1.log"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "${USER_MAPS}/${MAP}/${MAP}.endmap" -testMapFrames "${FRAMES}" -testMapSeed 1 "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^(TEST_MAP (ok|error|save_load|end_triggers|trigger_variable|trigger_resumed|suspended_run)|TRIGGER_ERROR)|^exit " \
        "${log}" | sed "s/^/  ${name}: /"
}

fail=0
check() {  # description, log, extended regex that one line must match
    if grep -a -E -q "$3" "$2"; then
        echo "PASS  $1"
    else
        echo "FAIL  $1 (no line matching: $3)"
        fail=$((fail + 1))
    fi
}
check_count() {  # description, log, extended regex, the number of lines that must match it
    local count
    count="$(grep -a -E -c "$3" "$2")"
    if [[ "${count}" == "$4" ]]; then
        echo "PASS  $1"
    else
        echo "FAIL  $1 (${count} lines matching, not $4: $3)"
        fail=$((fail + 1))
    fi
}
variable() {  # description, log, variable name, value at the end
    check "$1" "$2" "^TEST_MAP trigger_variable name=$3 value=$4$"
}

play EndTriggerWaits
play EndTriggerWaitsSaveLoad -testMapSaveFrame 200

for name in EndTriggerWaits EndTriggerWaitsSaveLoad; do
    log="${LOG_DIR}/${name}.log"
    check "${name}: the run passed" "${log}" "^TEST_MAP ok frames=${FRAMES} "
    check "${name}: the triggers are active, every function implemented" "${log}" \
        "^TEST_MAP end_triggers active=yes triggers=4 variables=5 .* missing_functions=-$"
    check "${name}: wait(1.5) resumes 45 frames after the start" "${log}" \
        "^TEST_MAP trigger_resumed trigger=\"Short wait\" frame=45 line_path=actions/1$"
    check "${name}: wait(Pause), 10 s, resumes 300 frames after the start" "${log}" \
        "^TEST_MAP trigger_resumed trigger=\"Long wait\" frame=300 line_path=actions/1$"
    check_count "${name}: two runs resumed" "${log}" "^TEST_MAP trigger_resumed " 2
    check "${name}: wait(100) still waits at the end" "${log}" \
        "^TEST_MAP suspended_run trigger=\"Still waiting\" resume_frame=3000 line_path=actions/0$"
    variable "${name}: the short wait went on after its line" "${log}" Short 2
    variable "${name}: so did the long one" "${log}" Long 2
    variable "${name}: after the clock of its frame" "${log}" SeenTicks 10
    variable "${name}: 10 seconds of the clock (the last pass of a game of 330 frames is frame 329)" "${log}" Ticks 10
    check_count "${name}: no trigger failed" "${log}" "^TRIGGER_ERROR " 0
done
check "EndTriggerWaitsSaveLoad: saved and loaded at frame 200 while two runs wait, the same logic CRC after the load" \
    "${LOG_DIR}/EndTriggerWaitsSaveLoad.log" \
    "^TEST_MAP save_load frame=200 loaded_frame=200 crc_before=([0-9A-F]{8}) crc_after=\1 "

echo "failed checks: ${fail}"
exit "${fail}"
