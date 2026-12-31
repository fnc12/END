#!/usr/bin/env bash
# Play every test replay headless and report PASS/FAIL (macOS), like the CI
# replay-tests workflow but on your own machine with your own game data.
#
#   ./scripts/qa/replays/run-replay-tests-macos.sh [GeneralsXZH.app] [replay dir]
#
# Defaults: ~/GeneralsX/Apps/GeneralsXZH.app; the replays are macos_*.rep from
# GeneralsReplays/GeneralsXZH/Replays and Tests/replays/macos (replays are
# deterministic per platform, so only macOS recordings). Replays in the old
# 4-byte wide char format are converted on the fly. With a replay dir given,
# only that dir is used. Maps come from GeneralsReplays/GeneralsXZH/Maps and from the END test
# maps built from the game's own maps (GENERATED_MAPS_DIR, default build/replay-maps:
# scripts/qa/maps/make_test_maps.py, the recipes in Tests/replays/generated-maps.json).
# Logs: logs/replay-tests/. A replay passes only if the game exits 0 AND actually
# compared CRCs (at least one REPLAY_CRC_COMPARE line) AND none of them mismatched.
# The compared CRCs are also written to logs/replay-tests/<name>.crc (frame, CRC), so
# runs on two platforms can be diffed.
#
# Tests/replays/save-start-replays.json adds replays that start from a save: recorded here first
# (-testMap ... -testMapSaveFrame), then played like the others (see the end of this script).
#
# Options (environment): EXTRA_ARGS=... extra game arguments (e.g.
# -ignoreReplaySyncErrors), NO_CONVERT=1 copy replays as they are, KEEP_DEBUG=<dir>
# keep the game's Debug folder, REPLAY_TIMEOUT=<seconds> (default 600).
#
# The run uses a throwaway profile (HOME is redirected to a temp folder), so your
# own settings, maps and replays are not touched. Game data is taken from
# ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals (or CNC_GENERALS_ZH_PATH /
# CNC_GENERALS_PATH if set). Exit code: number of failed replays (0 = all passed).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
if [[ $# -ge 2 ]]; then
    REPLAY_DIRS=("$2")
else
    REPLAY_DIRS=("${PROJECT_ROOT}/GeneralsReplays/GeneralsXZH/Replays" "${PROJECT_ROOT}/Tests/replays/macos")
fi
CONVERTER="${PROJECT_ROOT}/scripts/replays/convert_wchar32_replay.py"
LOG_DIR="${PROJECT_ROOT}/logs/replay-tests"
MAPS_DIR="${PROJECT_ROOT}/GeneralsReplays/GeneralsXZH/Maps"
GENERATED_MAPS_DIR="${GENERATED_MAPS_DIR:-${PROJECT_ROOT}/build/replay-maps}"
TIMEOUT_SECONDS="${REPLAY_TIMEOUT:-600}"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap '[ -n "${KEEP_DEBUG:-}" ] && cp -R "${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Debug/." "${KEEP_DEBUG}/" 2>/dev/null; rm -rf "${PROFILE}"' EXIT
USER_DATA="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH"
mkdir -p "${USER_DATA}/Maps" "${USER_DATA}/Replays" "${LOG_DIR}"
[[ -d "${MAPS_DIR}" ]] && cp -R "${MAPS_DIR}/." "${USER_DATA}/Maps/"
[[ -d "${GENERATED_MAPS_DIR}" ]] && cp -R "${GENERATED_MAPS_DIR}/." "${USER_DATA}/Maps/"

shopt -s nullglob
# A replay in a later dir replaces one with the same name in an earlier dir, so
# Tests/replays/macos can hold re-based copies of GeneralsReplays recordings.
replays=()
for dir in "${REPLAY_DIRS[@]}"; do
    for rep in "${dir}"/macos_*.rep; do
        kept=()
        for r in ${replays[@]+"${replays[@]}"}; do
            [[ "$(basename "${r}")" == "$(basename "${rep}")" ]] || kept+=("${r}")
        done
        replays=(${kept[@]+"${kept[@]}"} "${rep}")
    done
done
if (( ${#replays[@]} == 0 )); then
    echo "no macos_*.rep in ${REPLAY_DIRS[*]}" >&2
    exit 100
fi

# Save games (Tests/replays/save-games.json): a listed replay is played once more and the game
# saves at the given frame (-replaySaveFrame) and plays on. A save must not change the simulation,
# so that run must stay in sync too. Its log and CRCs are <name>.save<frame>.log / .crc.
runs=()
for rep in "${replays[@]}"; do runs+=("${rep}|"); done
SAVE_GAMES="${PROJECT_ROOT}/Tests/replays/save-games.json"
if [[ -f "${SAVE_GAMES}" ]]; then
    while read -r save_replay save_frame; do
        for rep in "${replays[@]}"; do
            [[ "$(basename "${rep}")" == "${save_replay}" ]] && runs+=("${rep}|${save_frame}")
        done
    done < <(python3 -I -c 'import json, sys
for entry in json.load(open(sys.argv[1])):
    print(entry["replay"], int(entry["saveFrame"]))' "${SAVE_GAMES}")
fi

# Traces (Tests/replays/trace-replays.json): a listed replay is played once more with -replayTrace
# (GameLogic/ReplayTrace.h). The trace only reads, so that run must give the CRCs of the plain run;
# its log, CRCs and trace database are <name>.trace.log / .trace.crc / .trace.sqlite.
TRACE_REPLAYS="${PROJECT_ROOT}/Tests/replays/trace-replays.json"
if [[ -f "${TRACE_REPLAYS}" ]]; then
    while read -r trace_replay; do
        for rep in "${replays[@]}"; do
            [[ "$(basename "${rep}")" == "${trace_replay}" ]] && runs+=("${rep}|trace")
        done
    done < <(python3 -I -c 'import json, sys
for entry in json.load(open(sys.argv[1])):
    print(entry["replay"])' "${TRACE_REPLAYS}")
fi

pass=0 fail=0
for run in "${runs[@]}"; do
    rep="${run%|*}"
    save_frame="${run##*|}"
    name="$(basename "${rep}")"
    label="${name}"
    save_args=()
    if [[ "${save_frame}" == trace ]]; then
        label="${name%.rep}.trace.rep"
        save_args=(-replayTrace "${LOG_DIR}/${name%.rep}.trace.sqlite")
    elif [[ -n "${save_frame}" ]]; then
        label="${name%.rep}.save${save_frame}.rep"
        save_args=(-replaySaveFrame "${save_frame}")
    fi
    # Old-format replays are converted; the converter refuses a replay that is already new.
    if [[ -n "${NO_CONVERT:-}" ]]; then cp "${rep}" "${USER_DATA}/Replays/${name}"; else
    python3 -I "${CONVERTER}" "${rep}" "${USER_DATA}/Replays/${name}" > /dev/null 2>&1 \
        || cp "${rep}" "${USER_DATA}/Replays/${name}"; fi
    log="${LOG_DIR}/${label%.rep}.log"
    start=$(date +%s)
    # macOS has no `timeout`; run-with-timeout.sh kills the run after TIMEOUT_SECONDS ("TIMEOUT: ...").
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless ${EXTRA_ARGS:-} ${save_args[@]+"${save_args[@]}"} -replay "${USER_DATA}/Replays/${name}" ) > "${log}" 2>&1
    code=$?
    secs=$(( $(date +%s) - start ))
    grep -a -o "REPLAY_CRC_COMPARE frame=[0-9]* inGame=0x[0-9A-F]*" "${log}" \
        | sed -E 's/.*frame=([0-9]+) inGame=0x([0-9A-F]+)/\1 \2/' > "${log%.log}.crc"
    compares=$(grep -a -c "REPLAY_CRC_COMPARE" "${log}")
    mismatches=$(grep -a -c "REPLAY_CRC_COMPARE.* MISMATCH" "${log}")
    trace_problem=""
    trace_note=""
    if [[ "${save_frame}" == trace ]]; then
        trace="${LOG_DIR}/${name%.rep}.trace.sqlite"
        # The game prints this line when the replay ended and the trace was closed.
        if [[ ! -s "${trace}" ]] || ! grep -a -q "\[ReplayTrace\] wrote" "${log}"; then
            trace_problem="no complete trace ${trace}"
        elif ! diff -q "${LOG_DIR}/${name%.rep}.crc" "${log%.log}.crc" > /dev/null 2>&1; then
            trace_problem="the CRCs differ from the run without -replayTrace"
        fi
        trace_note=", trace $(wc -c < "${trace}" 2>/dev/null | tr -d ' ') bytes"
    fi
    if (( code == 0 && compares == 0 )); then
        # The game only compares the CRC of the replay's local player. If that never happened
        # (map did not load, CRC sent by another slot, replay shorter than 100 frames), exit 0
        # means nothing, so it does not count as a pass.
        fail=$((fail + 1))
        echo "FAIL  ${label}  (${secs}s)  CRC was never compared  log: ${log}"
    elif (( code == 0 && mismatches == 0 )) && [[ -z "${trace_problem}" ]]; then
        pass=$((pass + 1))
        echo "PASS  ${label}  (${secs}s)  ${compares} CRC compares, all equal${trace_note}"
    else
        fail=$((fail + 1))
        detail="${trace_problem:+${trace_problem}  }$(grep -a -E "CRC Mismatch|Cannot open replay|Game Time" "${log}" | sort -u | tail -2 | tr '\n' ' ')"
        if [[ -z "${detail}" ]] && ! grep -a -q "Game Time" "${log}"; then
            detail="did not start simulating (bad header?)"
        fi
        echo "FAIL  ${label}  exit ${code} (${secs}s)  ${compares} compares, ${mismatches} mismatched  ${detail}  log: ${log}"
    fi
done
# Games saved and loaded (Tests/replays/save-start-replays.json, GeneralsMD Common/SaveGameReplay.h):
# the game plays the entry's test map headless (-testMap), saves at saveFrame, loads that save in the
# game and plays on to the last frame. The save holds the match's replay, so the continued game is
# recorded on from it: its replay (GENMAP, GENREP that carries its END map) is the match from its start (made from the game's own map: it
# stays in the throwaway profile). That replay is played back like the others and must give every CRC of the
# original replay, the ones before the save too (compare_save_start_crcs.py from frame 0;
# with "matchesOriginal": false the difference is only reported);
# with "trace", once more with -replayTrace (the same CRCs); always once more as <name>.nomap.rep with the map's folder
# taken out of the profile: the replay carries its END map (GENMAP, the Corridors playtest's "the map was not found on
# this device") and must play on it with the same CRCs. With "damagedSave", a copy of the replay that starts
# from a save (GENSAV, Common/ReplayStart.h: a game loaded from an older build's save) in the replay dir,
# SAVE_START_REPLAY, whose save is cut in its GameLogic block (damage_start_save.py) must be refused with exit
# code 1 and "did not load", not crash (no .crc: nothing is compared). Logs: <name>.record.log, <name>.log / .crc,
# <name>.trace.log / .crc / .sqlite, <name>.damaged.log.
SAVE_START="${PROJECT_ROOT}/Tests/replays/save-start-replays.json"
COMPARE_SAVE_START="${PROJECT_ROOT}/scripts/qa/replays/compare_save_start_crcs.py"
DAMAGE_START_SAVE="${PROJECT_ROOT}/scripts/qa/replays/damage_start_save.py"
SAVE_START_REPLAY="${USER_DATA}/Replays/macos_2p_pripyat_gui_save_start.rep"
if [[ -f "${SAVE_START}" ]]; then
    while read -r ss_name ss_map ss_frames ss_seed ss_save ss_original ss_trace ss_match ss_damaged; do
        record_log="${LOG_DIR}/${ss_name}.record.log"
        last_replay="${USER_DATA}/Replays/00000000.rep"
        rm -f "${last_replay}"
        start=$(date +%s)
        ( cd "${APP}/Contents/MacOS" && \
          CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
          "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless ${EXTRA_ARGS:-} \
            -testMap "${USER_DATA}/Maps/${ss_map}/${ss_map}.endmap" -testMapFrames "${ss_frames}" \
            -testMapSeed "${ss_seed}" -testMapSaveFrame "${ss_save}" ) > "${record_log}" 2>&1
        code=$?
        secs=$(( $(date +%s) - start ))
        if (( code != 0 )) || ! grep -a -q "TEST_MAP ok" "${record_log}" || [[ "$(head -c 6 "${last_replay}" 2>/dev/null)" != GENMAP ]]; then
            fail=$((fail + 1))
            echo "FAIL  ${ss_name}.rep  exit ${code} (${secs}s)  the game continued from the save was not recorded as the match from its start with its map (GENMAP)  log: ${record_log}"
            continue
        fi
        cp "${last_replay}" "${USER_DATA}/Replays/${ss_name}.rep"
        replay_size=$(wc -c < "${last_replay}" | tr -d ' ')
        variants=(plain)
        [[ "${ss_trace}" == True ]] && variants+=(trace)
        variants+=(nomap)
        for variant in "${variants[@]}"; do
            label="${ss_name}.rep"
            against_original=""
            trace_args=()
            if [[ "${variant}" == trace ]]; then
                label="${ss_name}.trace.rep"
                trace_args=(-replayTrace "${LOG_DIR}/${ss_name}.trace.sqlite")
            fi
            # The map taken out of the profile: the replay plays on the map it carries.
            map_away="${PROFILE}/${ss_map}.away"
            if [[ "${variant}" == nomap ]]; then
                label="${ss_name}.nomap.rep"
                mv "${USER_DATA}/Maps/${ss_map}" "${map_away}"
            fi
            log="${LOG_DIR}/${label%.rep}.log"
            start=$(date +%s)
            ( cd "${APP}/Contents/MacOS" && \
              CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
              "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless ${EXTRA_ARGS:-} ${trace_args[@]+"${trace_args[@]}"} -replay "${USER_DATA}/Replays/${ss_name}.rep" ) > "${log}" 2>&1
            code=$?
            [[ "${variant}" == nomap ]] && mv "${map_away}" "${USER_DATA}/Maps/${ss_map}"
            secs=$(( $(date +%s) - start ))
            grep -a -o "REPLAY_CRC_COMPARE frame=[0-9]* inGame=0x[0-9A-F]*" "${log}" \
                | sed -E 's/.*frame=([0-9]+) inGame=0x([0-9A-F]+)/\1 \2/' > "${log%.log}.crc"
            compares=$(grep -a -c "REPLAY_CRC_COMPARE" "${log}")
            mismatches=$(grep -a -c "REPLAY_CRC_COMPARE.* MISMATCH" "${log}")
            problem=""
            if [[ "${variant}" == trace ]]; then
                trace="${LOG_DIR}/${ss_name}.trace.sqlite"
                if [[ ! -s "${trace}" ]] || ! grep -a -q "\[ReplayTrace\] wrote" "${log}"; then
                    problem="no complete trace ${trace}"
                elif ! diff -q "${LOG_DIR}/${ss_name}.crc" "${log%.log}.crc" > /dev/null 2>&1; then
                    problem="the CRCs differ from the run without -replayTrace"
                fi
            elif [[ "${variant}" == nomap ]]; then
                if ! grep -a -q "REPLAY_MAP the replay plays on its own map" "${log}"; then
                    problem="the replay did not play on the map it carries"
                elif ! diff -q "${LOG_DIR}/${ss_name}.crc" "${log%.log}.crc" > /dev/null 2>&1; then
                    problem="the CRCs differ from the run with the map in the profile"
                elif [[ -n "$(find "${USER_DATA}/Replays/Maps" -type f 2>/dev/null)" ]]; then
                    problem="the copy of the map the replay carries is left in Replays/Maps"
                fi
            elif ! against_original="$(python3 -I "${COMPARE_SAVE_START}" "${LOG_DIR}/${ss_original%.rep}.crc" "${log%.log}.crc" 0)"; then
                # "matchesOriginal": false: a load does not yet restore the game exactly, so the difference
                # from the original is reported, not failed (Tests/replays/macos/README.md).
                if [[ "${ss_match}" == True ]]; then
                    problem="${against_original}"
                else
                    against_original="not the original's after the load (known): ${against_original}"
                fi
            fi
            if (( code == 0 && compares > 0 && mismatches == 0 )) && [[ -z "${problem}" ]]; then
                pass=$((pass + 1))
                echo "PASS  ${label}  (${secs}s)  ${compares} CRC compares, all equal${against_original:+, ${against_original}}, replay ${replay_size} bytes"
            else
                fail=$((fail + 1))
                echo "FAIL  ${label}  exit ${code} (${secs}s)  ${compares} compares, ${mismatches} mismatched  ${problem}  log: ${log}"
                # The profile's map cache as this run found it (a run once failed to read it, 04/12/2026).
                cp "${USER_DATA}/Maps/MapCache.ini" "${log%.log}.MapCache.ini" 2>/dev/null || true
            fi
        done
        if [[ "${ss_damaged}" == True ]]; then
            label="${ss_name}.damaged.rep"
            log="${LOG_DIR}/${label%.rep}.log"
            damaged_replay="${USER_DATA}/Replays/${label}"
            start=$(date +%s)
            if ! damage_note="$(python3 -I "${DAMAGE_START_SAVE}" "${SAVE_START_REPLAY}" "${damaged_replay}" 2>&1)"; then
                fail=$((fail + 1))
                echo "FAIL  ${label}  the damaged replay was not made: ${damage_note}"
                continue
            fi
            ( cd "${APP}/Contents/MacOS" && \
              CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
              "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless ${EXTRA_ARGS:-} -replay "${damaged_replay}" ) > "${log}" 2>&1
            code=$?
            secs=$(( $(date +%s) - start ))
            if [[ "${code}" == 1 ]] && grep -a -q "REPLAY_START_SAVE.*did not load" "${log}"; then
                pass=$((pass + 1))
                echo "PASS  ${label}  (${secs}s)  refused, did not crash (${damage_note})"
            else
                fail=$((fail + 1))
                echo "FAIL  ${label}  exit ${code} (${secs}s)  a save that does not load must be refused with exit code 1, not crash  log: ${log}"
            fi
        fi
    done < <(python3 -I -c 'import json, sys
for entry in json.load(open(sys.argv[1])):
    print(entry["name"], entry["map"], int(entry["frames"]), int(entry["seed"]), int(entry["saveFrame"]), entry["original"], bool(entry.get("trace")), bool(entry.get("matchesOriginal", True)), bool(entry.get("damagedSave")))' "${SAVE_START}")
fi

echo "Results: ${pass} passed, ${fail} failed"
exit "${fail}"
