#!/usr/bin/env bash
# Headless test (macOS): victory by the map's triggers (the map rule victory = triggers, END-CORRIDORS C6). The engine
# then never defeats a player for having nothing left; a player is defeated by the trigger action player.defeat (or
# by being killed otherwise: a surrender, a player who left), and the game ends as always when one alliance is left.
#
# Usage:
#   ./scripts/qa/maps/run-victory-triggers-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# The maps are built at run time in a throwaway profile's user Maps folder from a stock map of the game's MapsZH.big
# (Tournament Desert; nothing from the game is written into the repository): the trigger set
# victory-triggers/victory-triggers.etg (at 5 s player.defeat(player(2)), at 10 s player.defeat(player(3))) turned into
# an .endmap by `end-editor-cli --end-map`, then given three slots, each alone in its team (add_slot_rules.py): a human
# without a start position or starting objects (it owns nothing at all) and two computers the map drives at start
# positions 1 and 2 with their faction's starting objects.
#   - VictoryTriggers (victory-triggers/slots-triggers.json, victory = triggers): the human owns nothing and is not
#     defeated; at frame 150 the computer of slot 2 is defeated (its objects die then: Player::killPlayer, as
#     VictoryConditions does for every defeated player), the game goes on (two alliances left); at frame 300 the
#     computer of slot 3 is defeated and the human wins alone at frame 300 (-testMapResult).
#   - the same with -testMapSaveFrame 200: saved and loaded between the two defeats; the defeat of slot 2 is kept (a
#     killed player stays killed, Player's saved isPlayerDead), so the human still wins alone at frame 300.
#   - VictoryEngine (victory-triggers/slots-engine.json, no map rule: victory by the engine, as every map without the
#     rule): the human owning nothing is defeated at once, player.defeat at frame 150 defeats slot 2 too, and the
#     computer of slot 3 wins at about frame 150.
# Logs: logs/victory-triggers/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds per run (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=600
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
RULES_TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_slot_rules.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/victory-triggers"
LOG_DIR="${PROJECT_ROOT}/logs/victory-triggers"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
"${CLI}" --end-map "${PROFILE}/stock.map" "${TEST_DIR}/victory-triggers.etg" "${PROFILE}/triggers.endmap" || exit 100
for made in VictoryTriggers:slots-triggers.json VictoryEngine:slots-engine.json; do
    map="${made%%:*}"
    mkdir -p "${USER_MAPS}/${map}"
    python3 -I "${RULES_TOOL}" "${PROFILE}/triggers.endmap" "${USER_MAPS}/${map}/${map}.endmap" "${TEST_DIR}/${made#*:}" \
        || exit 100
done

play() {  # map name, log name, extra arguments...
    local map="$1" name="$2" log="${LOG_DIR}/$2.log"
    shift 2
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "${USER_MAPS}/${map}/${map}.endmap" -testMapFrames "${FRAMES}" -testMapSeed 1 \
          -testMapFaction FactionAmerica -testMapTeam 1 -testMapAI 2 -testMapAIFaction 'FactionChina;FactionGLA' \
          -testMapAIStart '1;2' -testMapAITeam '2;3' -testMapResult -testMapDeathLog "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^(TEST_MAP (start|slot|ok|error|result|end_triggers)|TRIGGER_ERROR|\[GameStart\])|^exit " "${log}" |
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
# The name the result and death lines give the player of a slot (its TEST_MAP slot line).
slot_player() {  # log, slot index
    grep -a -E "^TEST_MAP slot index=$2 " "$1" | sed -E "s/.* player_name=([^ ]+) .*/\1/" | tr -d "'" | head -1
}

play VictoryTriggers VictoryTriggers
play VictoryTriggers VictoryTriggersSaveLoad -testMapSaveFrame 200
play VictoryEngine VictoryEngine

for name in VictoryTriggers VictoryTriggersSaveLoad; do
    log="${LOG_DIR}/${name}.log"
    human="$(slot_player "${log}" 0)"
    second="$(slot_player "${log}" 1)"
    check "${name}: the run passed, the game decided" "${log}" "^TEST_MAP ok frames=301 mode=skirmish "
    check "${name}: the triggers are active, every function implemented" "${log}" \
        "^TEST_MAP end_triggers active=yes triggers=1 variables=1 .* missing_functions=-$"
    check "${name}: the human owns nothing (no start position, no starting objects)" "${log}" \
        "^TEST_MAP slot_start index=0 start=-$"
    check "${name}: the human (${human}) wins alone at frame 300, after the defeat of slot 3" "${log}" \
        "^TEST_MAP result winner=${human} frame=300$"
    check "${name}: the objects of slot 2 (${second}) die at its defeat, frame 150" "${log}" \
        "^TEST_MAP death frame=15[0-9] victim=[0-9]+ template=[A-Za-z_]+ owner=${second} "
    check_none "${name}: no trigger failed" "${log}" "^TRIGGER_ERROR "
done
check "VictoryTriggersSaveLoad: saved and loaded at frame 200" "${LOG_DIR}/VictoryTriggersSaveLoad.log" \
    "^TEST_MAP save_load frame=200 "

log="${LOG_DIR}/VictoryEngine.log"
third="$(slot_player "${log}" 2)"
check "VictoryEngine: the run passed, the game decided" "${log}" "^TEST_MAP ok frames=1[5-9][0-9] mode=skirmish "
check "VictoryEngine: the computer of slot 3 (${third}) wins alone: the human owning nothing was defeated at once" \
    "${log}" "^TEST_MAP result winner=${third} frame=1[5-9][0-9]$"

echo "failed checks: ${fail}"
exit "${fail}"
