#!/usr/bin/env bash
# Headless test (macOS): the trigger calls about a player (END-CORRIDORS C9): side(name), player.side(player),
# difficulty(name), player.difficulty(player), player.are_allies(player, player), and player(N) of an empty slot, in a
# game of three slots, also after a save and a load.
#
# Usage:
#   ./scripts/qa/maps/run-player-calls-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# The map is built at run time in a throwaway profile's user Maps folder from a stock map of the game's MapsZH.big
# (Tournament Desert; nothing from the game is written into the repository): the trigger set player-calls/player-calls.etg
# turned into an .endmap by `end-editor-cli --end-map`, then given the slots of player-calls/slots.json
# (add_slot_rules.py): slot 1 a human of USA without a start position or starting objects, in team 1; slot 2 a skirmish
# computer of China, easy, at start position 1, in team 2; slot 3 a computer of the GLA Toxin General, hard, that the map
# drives (controller = map), at start position 2, in team 1; slot 4 empty; victory by the map's triggers. Every 5 s
# (frames 150 and 300) the triggers ask each fact again and count the ticks it held in its variable:
#   - the sides: America, China, GLAToxinGeneral (the general's own Side, not the BaseSide GLA);
#   - the difficulties: the human's is the game's (NORMAL in a skirmish), the computers' their slots' (EASY; HARD for the
#     one the map drives, whose difficulty no brain uses);
#   - allies: the human and the map's computer (one team) both ways; not the human and the other computer, not the two
#     computers, not the human and himself;
#   - player(4), an empty slot: no player, with no side and no difficulty.
# The same with -testMapSaveFrame 200: saved and loaded between the two ticks, every count is 2 as well.
# Logs: logs/player-calls/. Exit code: number of failed checks.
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
RULES_TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_slot_rules.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/player-calls"
LOG_DIR="${PROJECT_ROOT}/logs/player-calls"
MAP=PlayerCalls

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
"${CLI}" --end-map "${PROFILE}/stock.map" "${TEST_DIR}/player-calls.etg" "${PROFILE}/triggers.endmap" || exit 100
python3 -I "${RULES_TOOL}" "${PROFILE}/triggers.endmap" "${USER_MAPS}/${MAP}/${MAP}.endmap" "${TEST_DIR}/slots.json" \
    || exit 100

play() {  # log name, extra arguments...
    local name="$1" log="${LOG_DIR}/$1.log"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "${USER_MAPS}/${MAP}/${MAP}.endmap" -testMapFrames "${FRAMES}" -testMapSeed 1 \
          -testMapFaction FactionAmerica -testMapTeam 1 -testMapAI 2 \
          -testMapAIFaction 'FactionChina;FactionGLAToxinGeneral' -testMapAIStart '1;2' -testMapAITeam '2;1' \
          -testMapAIDifficulty 'easy;hard' "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^(TEST_MAP (start|slot|ok|error|save_load|end_triggers|trigger_variable)|TRIGGER_ERROR)|^exit " "${log}" |
        sed "s/^/  ${name}: /"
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
check_none() {  # description, log, extended regex that no line may match
    if grep -a -E -q "$3" "$2"; then
        echo "FAIL  $1 (a line matching: $3)"
        fail=$((fail + 1))
    else
        echo "PASS  $1"
    fi
}
variable() {  # description, log, variable name, value at the end
    check "$1" "$2" "^TEST_MAP trigger_variable name=$3 value=$4$"
}

play PlayerCalls
play PlayerCallsSaveLoad -testMapSaveFrame 200

for name in PlayerCalls PlayerCallsSaveLoad; do
    log="${LOG_DIR}/${name}.log"
    check "${name}: the run passed" "${log}" "^TEST_MAP ok frames=${FRAMES} mode=skirmish "
    check "${name}: the triggers are active, every function implemented" "${log}" \
        "^TEST_MAP end_triggers active=yes triggers=1 variables=15 .* missing_functions=-$"
    check "${name}: slot 2 is the skirmish computer, easy" "${log}" \
        "^TEST_MAP slot index=1 .*faction=FactionChina controller=computer difficulty=easy ai=AISkirmishPlayer "
    check "${name}: slot 3 is the computer the map drives, hard" "${log}" \
        "^TEST_MAP slot index=2 .*faction=FactionGLAToxinGeneral controller=computer difficulty=hard ai=AIPlayer "
    variable "${name}: two ticks" "${log}" Ticks 2
    variable "${name}: the human's side is America" "${log}" HumanAmerica 2
    variable "${name}: the computer's side is China" "${log}" ComputerChina 2
    variable "${name}: the map's computer's side is GLAToxinGeneral" "${log}" MapToxinGeneral 2
    variable "${name}: its side is not the BaseSide GLA" "${log}" MapBaseSideGLA 0
    variable "${name}: the human's difficulty is the game's, NORMAL" "${log}" HumanNormal 2
    variable "${name}: the skirmish computer's difficulty is EASY" "${log}" ComputerEasy 2
    variable "${name}: the map's computer's difficulty is HARD" "${log}" MapHard 2
    variable "${name}: the human and the map's computer are allies" "${log}" HumanMapAllies 2
    variable "${name}: so are the map's computer and the human" "${log}" MapHumanAllies 2
    variable "${name}: the human and the skirmish computer are not" "${log}" HumanComputerAllies 0
    variable "${name}: the two computers are not" "${log}" ComputerMapAllies 0
    variable "${name}: the human is not his own ally" "${log}" HumanSelfAllies 0
    variable "${name}: the empty slot 4 has no player" "${log}" EmptySlotNoPlayer 2
    variable "${name}: nor a side or a difficulty" "${log}" EmptySlotNoSideNoDifficulty 2
    check_none "${name}: no trigger failed" "${log}" "^TRIGGER_ERROR "
done
check "PlayerCallsSaveLoad: saved and loaded at frame 200" "${LOG_DIR}/PlayerCallsSaveLoad.log" \
    "^TEST_MAP save_load frame=200 "

echo "failed checks: ${fail}"
exit "${fail}"
