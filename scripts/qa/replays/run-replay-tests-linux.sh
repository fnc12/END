#!/usr/bin/env bash
# Play every test replay headless and report PASS/FAIL (Linux), the counterpart of
# run-replay-tests-macos.sh and run-replay-tests-windows.ps1. The replays are the macOS
# recordings, so a pass here means the Linux build simulates exactly like the macOS one
# (cross-platform determinism).
#
#   ./scripts/qa/replays/run-replay-tests-linux.sh <END binary> [replay dir]
#
# The binary is e.g. build/linux64-deploy/GeneralsMD/END (its shared libraries are
# found in the build tree) or a deployed END with the libraries next to it.
# Defaults: replays are macos_*.rep from GeneralsReplays/GeneralsXZH/Replays and
# Tests/replays/macos (a later dir replaces a replay with the same name); with a replay dir
# given, only that dir is used. Old 4-byte wide char replays are converted with
# convert_wchar32_replay.py. Maps come from GeneralsReplays/GeneralsXZH/Maps (or MAPS_DIR) and
# from the END test maps built from the game's own maps (GENERATED_MAPS_DIR, default
# build/replay-maps: scripts/qa/maps/make_test_maps.py).
# Game data: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH, else ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals.
#
# The run uses a throwaway user data folder (GENERALSX_USER_DATA_DIR under WORK_DIR, default
# TMPDIR or /tmp), so the real profile, maps and replays are not touched. The game runs with
# -headless (no window, no GPU, no SDL video). Its working directory is a staged folder holding
# the three loose stock files (Data/Scripts/SkirmishScripts.scb, MultiplayerScripts.scb,
# Scripts.ini): on Windows they are only looked up in the working directory, and without
# SkirmishScripts.scb the skirmish AI gets no teams and the replay desyncs at once. (On Linux
# they are also found through the asset root, CNC_GENERALS_ZH_PATH; staging makes it certain.)
# Logs: logs/replay-tests/ (<name>.log, and <name>.crc with the compared CRCs as
# "frame crc" lines, for diffing against another platform).
#
# Tests/replays/save-start-replays.json adds replays that start from a save: recorded here first
# (-testMap ... -testMapSaveFrame), then played like the others (see the end of this script).
#
# Options (environment): EXTRA_ARGS=... extra game arguments (e.g. -ignoreReplaySyncErrors),
# NO_CONVERT=1 copy replays as they are, KEEP_DEBUG=<dir> keep the game's Debug folder (deep CRC
# dumps written on a mismatch), REPLAY_TIMEOUT=<seconds> (default 900), WORK_DIR=<dir>.
#
# A replay passes only if the game exits 0 AND compared at least one CRC (REPLAY_CRC_COMPARE
# lines) AND none of them mismatched. Exit code: number of failed replays (0 = all passed).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
[[ $# -ge 1 ]] || { echo "usage: $0 <END binary> [replay dir]" >&2; exit 100; }
GAME="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
[[ -x "${GAME}" ]] || { echo "not an executable: $1" >&2; exit 100; }
if [[ $# -ge 2 ]]; then
    REPLAY_DIRS=("$2")
else
    REPLAY_DIRS=("${PROJECT_ROOT}/GeneralsReplays/GeneralsXZH/Replays" "${PROJECT_ROOT}/Tests/replays/macos")
fi
CONVERTER="${PROJECT_ROOT}/scripts/replays/convert_wchar32_replay.py"
LOG_DIR="${PROJECT_ROOT}/logs/replay-tests"
MAPS_DIR="${MAPS_DIR:-${PROJECT_ROOT}/GeneralsReplays/GeneralsXZH/Maps}"
GENERATED_MAPS_DIR="${GENERATED_MAPS_DIR:-${PROJECT_ROOT}/build/replay-maps}"
TIMEOUT_SECONDS="${REPLAY_TIMEOUT:-900}"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }

# REPLAY_DOCKER_IMAGE=<image>: run this script inside that image (e.g. generalsx/linux-builder:latest,
# which scripts/build/linux/docker-build-linux-zh.sh builds with). Needed when the binary was built
# in the container against a newer glibc/libstdc++ than the host has. Every path is mounted at the
# same place, so logs land in this checkout as usual.
if [[ -n "${REPLAY_DOCKER_IMAGE:-}" && -z "${REPLAY_IN_DOCKER:-}" ]]; then
    work_root="${WORK_DIR:-${TMPDIR:-/tmp}}"
    mounts=()
    [[ -n "${KEEP_DEBUG:-}" ]] && mkdir -p "${KEEP_DEBUG}" && KEEP_DEBUG="$(cd "${KEEP_DEBUG}" && pwd)"
    for d in "${KEEP_DEBUG:-}" "${PROJECT_ROOT}" "${ZH_DATA}" "${GEN_DATA}" "$(dirname "${GAME}")" "${work_root}" ${2:+"$(cd "$2" && pwd)"} "${MAPS_DIR}" "${GENERATED_MAPS_DIR}"; do
        [[ -d "${d}" ]] && mounts+=(-v "${d}:${d}")
    done
    # GENERALSX_* settings (e.g. GENERALSX_NAMEKEY_DUMP) reach the game in the container too.
    passenv=()
    while IFS= read -r v; do passenv+=(-e "${v}"); done < <(compgen -e | grep '^GENERALSX_' | grep -v '^GENERALSX_USER_DATA_DIR$')
    exec docker run --rm --user "$(id -u):$(id -g)" --memory 8g --memory-swap 8g --cpus 4 --network none "${mounts[@]}" ${passenv[@]+"${passenv[@]}"} \
        -e REPLAY_IN_DOCKER=1 -e HOME=/tmp -e WORK_DIR="${work_root}" \
        -e CNC_GENERALS_ZH_PATH="${ZH_DATA}" -e CNC_GENERALS_PATH="${GEN_DATA}" -e MAPS_DIR="${MAPS_DIR}" -e GENERATED_MAPS_DIR="${GENERATED_MAPS_DIR}" \
        -e EXTRA_ARGS="${EXTRA_ARGS:-}" -e NO_CONVERT="${NO_CONVERT:-}" -e KEEP_DEBUG="${KEEP_DEBUG:-}" \
        -e REPLAY_TIMEOUT="${TIMEOUT_SECONDS}" -w "${PROJECT_ROOT}" \
        "${REPLAY_DOCKER_IMAGE}" "${PROJECT_ROOT}/scripts/qa/replays/run-replay-tests-linux.sh" "${GAME}" ${2:+"$(cd "$2" && pwd)"}
fi

WORK="$(mktemp -d "${WORK_DIR:-${TMPDIR:-/tmp}}/replay-profile-XXXXXXXX")"
trap '[ -n "${KEEP_DEBUG:-}" ] && [ -d "${WORK}/user/Debug" ] && mkdir -p "${KEEP_DEBUG}" && cp -R "${WORK}/user/Debug/." "${KEEP_DEBUG}/"; rm -rf "${WORK}"' EXIT
USER_DATA="${WORK}/user"
GAME_DIR="${WORK}/game"
mkdir -p "${USER_DATA}/Maps" "${USER_DATA}/Replays" "${GAME_DIR}/Data/Scripts" "${LOG_DIR}"
[[ -d "${MAPS_DIR}" ]] && cp -R "${MAPS_DIR}/." "${USER_DATA}/Maps/"
[[ -d "${GENERATED_MAPS_DIR}" ]] && cp -R "${GENERATED_MAPS_DIR}/." "${USER_DATA}/Maps/"
for loose in SkirmishScripts.scb MultiplayerScripts.scb Scripts.ini; do
    [[ -f "${ZH_DATA}/Data/Scripts/${loose}" ]] && cp "${ZH_DATA}/Data/Scripts/${loose}" "${GAME_DIR}/Data/Scripts/"
done

shopt -s nullglob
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

# Shared libraries: next to the binary (a deployed folder), or, for a binary straight from a
# CMake build tree (build/<preset>/GeneralsMD/END), the build root (libgamespy.so) and
# the fetched SDL3 / SDL3_image / DXVK libraries.
GAME_LIBS="$(dirname "${GAME}")"
BUILD_ROOT="$(dirname "$(dirname "${GAME}")")"
if [[ -f "${BUILD_ROOT}/CMakeCache.txt" ]]; then
    for d in "${BUILD_ROOT}" "${BUILD_ROOT}/_deps/sdl3-build" "${BUILD_ROOT}/_deps/sdl3_image-build" "${BUILD_ROOT}/_deps/dxvk-src/lib"; do
        [[ -d "${d}" ]] && GAME_LIBS="${GAME_LIBS}:${d}"
    done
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
    ( cd "${GAME_DIR}" && \
      GENERALSX_USER_DATA_DIR="${USER_DATA}" CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" \
      LD_LIBRARY_PATH="${GAME_LIBS}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" "${GAME}" -headless ${EXTRA_ARGS:-} ${save_args[@]+"${save_args[@]}"} -replay "${USER_DATA}/Replays/${name}" ) > "${log}" 2>&1
    code=$?
    (( code == 124 )) && code=timeout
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
    if [[ "${code}" == 0 ]] && (( compares == 0 )); then
        # Exit 0 without a single compared CRC (map did not load, CRC sent by another slot,
        # replay too short) means nothing, so it does not count as a pass.
        fail=$((fail + 1))
        echo "FAIL  ${label}  (${secs}s)  CRC was never compared  log: ${log}"
    elif [[ "${code}" == 0 ]] && (( mismatches == 0 )) && [[ -z "${trace_problem}" ]]; then
        pass=$((pass + 1))
        echo "PASS  ${label}  (${secs}s)  ${compares} CRC compares, all equal${trace_note}"
    else
        fail=$((fail + 1))
        detail="${trace_problem:+${trace_problem}  }$(grep -a -E "CRC Mismatch|Cannot open replay|Game Time" "${log}" | sort -u | tail -2 | tr '\n' ' ')"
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
run_game() {
    ( cd "${GAME_DIR}" && \
      GENERALSX_USER_DATA_DIR="${USER_DATA}" CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" \
      LD_LIBRARY_PATH="${GAME_LIBS}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" "${GAME}" -headless ${EXTRA_ARGS:-} "$@" )
}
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
        run_game -testMap "${USER_DATA}/Maps/${ss_map}/${ss_map}.endmap" -testMapFrames "${ss_frames}" \
            -testMapSeed "${ss_seed}" -testMapSaveFrame "${ss_save}" > "${record_log}" 2>&1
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
            map_away="${WORK}/${ss_map}.away"
            if [[ "${variant}" == nomap ]]; then
                label="${ss_name}.nomap.rep"
                mv "${USER_DATA}/Maps/${ss_map}" "${map_away}"
            fi
            log="${LOG_DIR}/${label%.rep}.log"
            start=$(date +%s)
            run_game ${trace_args[@]+"${trace_args[@]}"} -replay "${USER_DATA}/Replays/${ss_name}.rep" > "${log}" 2>&1
            code=$?
            [[ "${variant}" == nomap ]] && mv "${map_away}" "${USER_DATA}/Maps/${ss_map}"
            (( code == 124 )) && code=timeout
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
            if [[ "${code}" == 0 ]] && (( compares > 0 && mismatches == 0 )) && [[ -z "${problem}" ]]; then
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
            run_game -replay "${damaged_replay}" > "${log}" 2>&1
            code=$?
            (( code == 124 )) && code=timeout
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
