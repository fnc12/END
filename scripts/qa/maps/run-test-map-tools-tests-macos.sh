#!/usr/bin/env bash
# Headless test (macOS) of the -testMap tools for game results (Common/TestMap.h): -testMapResult, -testMapDeathLog,
# -testMapTeam and -testMapAIDifficulty with one difficulty per AI slot.
#
# Usage:
#   ./scripts/qa/maps/run-test-map-tools-tests-macos.sh [GeneralsXZH.app]
#
# Stock maps of MapsZH.big (nothing from the game is written into the repository), played headless:
#   - Decided: Tournament Desert, the local player America against a China AI whose Command Center and dozer are
#     killed at frame 30 (-testMapKill): their death lines (no killer), the AI's debris after them, the run ends when
#     the AI is defeated with "TEST_MAP result winner=player0" and passes.
#   - Fight: the same map, an idle local player against a hard China AI: the AI's units kill the local player's dozer
#     and Command Center (death lines with the killer's id and template), the run ends at the AI's victory
#     ("winner=player1") and passes although the local player lost.
#   - Draw: 300 frames, nothing decided: "TEST_MAP result draw frame=300".
#   - Slots: Tournament Continent with three AI opponents, -testMapAIDifficulty 'easy;hard' (the third slot takes the
#     list's last difficulty) and -testMapTeam 2: the slot lines give each player's difficulty and the local team.
#   - BadTeam, BadTeamText: -testMapTeam 7 and -testMapTeam two are refused with a line and the local player has no
#     team.
#   - Plain: without the new options none of their lines is printed.
# Logs: logs/test-map-tools/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
LOG_DIR="${PROJECT_ROOT}/logs/test-map-tools"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${MAPS}/ToolsDesert" "${MAPS}/ToolsContinent" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' \
    "${MAPS}/ToolsDesert/ToolsDesert.map" || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Continent\Tournament Continent.map' \
    "${MAPS}/ToolsContinent/ToolsContinent.map" || { echo "could not read Tournament Continent from MapsZH.big" >&2; exit 100; }

play() {  # log name, map, more game arguments
    local log="${LOG_DIR}/$1.log"
    local map="$2"
    shift 2
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${map}" \
          -testMapSeed 7 "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}

failures=0
check() {  # description, log name, extended regular expression a line must match
    if grep -aEq "$3" "${LOG_DIR}/$2.log"; then
        echo "ok: $1"
    else
        echo "FAILED: $1 (${LOG_DIR}/$2.log)"
        failures=$((failures + 1))
    fi
}
check_none() {  # description, log name, extended regular expression no line may match
    if grep -aEq "$3" "${LOG_DIR}/$2.log"; then
        echo "FAILED: $1 (${LOG_DIR}/$2.log)"
        failures=$((failures + 1))
    else
        echo "ok: $1"
    fi
}

play Decided ToolsDesert -testMapFrames 3000 -testMapAI 1 -testMapFaction FactionAmerica -testMapAIFaction FactionChina \
    -testMapResult -testMapDeathLog -testMapKill 'ChinaCommandCenter,NORMAL,30;ChinaVehicleDozer,EXPLODED,30'
check "decided: the local player's slot line" Decided \
    "^TEST_MAP slot index=0 player_index=[0-9]+ player_name=player0 faction=FactionAmerica controller=human difficulty=- ai=- team=- local=yes$"
check "decided: the AI's slot line" Decided \
    "^TEST_MAP slot index=1 player_index=[0-9]+ player_name=player1 faction=FactionChina controller=computer difficulty=medium ai=AISkirmishPlayer team=- local=no$"
check "decided: the Command Center's death" Decided \
    "^TEST_MAP death frame=30 victim=[0-9]+ template=ChinaCommandCenter owner=player1 killer=0 killer_template=- x=[0-9.]+ y=[0-9.]+ killer_owner=- cost=[1-9][0-9]* under_construction=no$"
check "decided: the dozer's death" Decided \
    "^TEST_MAP death frame=30 victim=[0-9]+ template=ChinaVehicleDozer owner=player1 killer=0 killer_template=- x=[0-9.]+ y=[0-9.]+ killer_owner=- cost=[1-9][0-9]* under_construction=no$"
check "decided: the debris' deaths" Decided "^TEST_MAP death frame=[0-9]+ victim=[0-9]+ template=GenericDebris owner=player1 "
check "decided: player0 won" Decided "^TEST_MAP result winner=player0 frame=[0-9]+$"
check "decided: the run ended at the victory and passed" Decided "^TEST_MAP ok frames=([3-9][0-9]|[0-9]{3}|[12][0-9]{3}) "
check "decided: exit 0" Decided "^exit 0$"

play Fight ToolsDesert -testMapFrames 30000 -testMapAI 1 -testMapAIDifficulty hard -testMapFaction FactionAmerica \
    -testMapAIFaction FactionChina -testMapStart 1 -testMapAIStart 2 -testMapResult -testMapDeathLog
check "fight: the hard AI's slot line" Fight "^TEST_MAP slot index=1 .* faction=FactionChina controller=computer difficulty=hard "
check "fight: a death of the local player's with its killer" Fight \
    "^TEST_MAP death frame=[0-9]+ victim=[0-9]+ template=America[A-Za-z]+ owner=player0 killer=[1-9][0-9]* killer_template=China[A-Za-z]+ "
check "fight: player1 won" Fight "^TEST_MAP result winner=player1 frame=[0-9]+$"
check "fight: a lost game is a passed run" Fight "^TEST_MAP ok "
check "fight: exit 0" Fight "^exit 0$"

play Draw ToolsDesert -testMapFrames 300 -testMapAI 1 -testMapResult
check "draw: the result" Draw "^TEST_MAP result draw frame=300$"
check "draw: passed" Draw "^TEST_MAP ok frames=300 "
check_none "draw: no death lines without -testMapDeathLog" Draw "^TEST_MAP death "

play Slots ToolsContinent -testMapFrames 30 -testMapAI 3 -testMapAIDifficulty 'easy;hard' -testMapTeam 2
check "slots: the local player on team 2" Slots "^TEST_MAP slot index=0 .* controller=human difficulty=- ai=- team=2 local=yes$"
check "slots: the first AI easy" Slots "^TEST_MAP slot index=1 .* controller=computer difficulty=easy ai=AISkirmishPlayer team=- local=no$"
check "slots: the second AI hard" Slots "^TEST_MAP slot index=2 .* controller=computer difficulty=hard ai=AISkirmishPlayer team=- local=no$"
check "slots: the third AI the list's last" Slots "^TEST_MAP slot index=3 .* controller=computer difficulty=hard ai=AISkirmishPlayer team=- local=no$"
check "slots: the start line gives the first AI's difficulty" Slots "^TEST_MAP start .* ai=3 difficulty=0$"
check_none "slots: no result line without -testMapResult" Slots "^TEST_MAP result "

play BadTeam ToolsDesert -testMapFrames 30 -testMapAI 1 -testMapTeam 7
check "bad team: refused" BadTeam "^TEST_MAP unknown team 7, using no team \(teams 1 to 4\)$"
check "bad team: the local player has no team" BadTeam "^TEST_MAP slot index=0 .* team=- local=yes$"

play BadTeamText ToolsDesert -testMapFrames 30 -testMapAI 1 -testMapTeam two
check "bad team text: refused" BadTeamText "^TEST_MAP unknown team two, using no team \(teams 1 to 4\)$"
check "bad team text: the local player has no team" BadTeamText "^TEST_MAP slot index=0 .* team=- local=yes$"

play Plain ToolsDesert -testMapFrames 30 -testMapAI 1 -testMapAIDifficulty hard
check "plain: the start line as before" Plain "^TEST_MAP start .* ai=1 difficulty=2$"
check_none "plain: no slot, death or result lines" Plain "^TEST_MAP (slot|death|result) "

echo "${failures} failed"
exit "${failures}"
