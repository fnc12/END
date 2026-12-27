#!/usr/bin/env bash
# Headless test (macOS) of -testMapFaction observer (Common/TestMapGameStarter.h): the local seat of a -testMap game
# observes as an observer slot of the skirmish lobby does, so -testMapAI may fill every start position of the map (a
# match of AI players only, for recording).
#
# Usage:
#   ./scripts/qa/maps/run-test-map-observer-test-macos.sh [GeneralsXZH.app]
#
# Tournament Continent of MapsZH.big (4 start positions; nothing from the game is written into the repository), played
# headless with -testMapFaction observer -testMapAI 4:
#   - Decided: the local seat observes (FactionObserver, no start position, no objects) and four hard AI players take
#     every start position. The first AI (America) is left alone, the three China AIs lose their Command Center and
#     dozer at frame 30 (-testMapKill): the run ends at the AI's victory ("winner=player1") and passes.
#   - Draw: 300 frames, nothing decided ("Observer" in another case): the observer's run passes with no objects.
# Logs: logs/test-map-observer/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
LOG_DIR="${PROJECT_ROOT}/logs/test-map-observer"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${MAPS}/ObserverContinent" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Continent\Tournament Continent.map' \
    "${MAPS}/ObserverContinent/ObserverContinent.map" || { echo "could not read Tournament Continent from MapsZH.big" >&2; exit 100; }

play() {  # log name, more game arguments
    local log="${LOG_DIR}/$1.log"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap ObserverContinent -testMapSeed 7 -testMapAI 4 -testMapResult "$@" ) > "${log}" 2>&1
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

play Decided -testMapFrames 3000 -testMapFaction observer -testMapAIDifficulty hard \
    -testMapAIFaction 'FactionAmerica;FactionChina;FactionChinaTankGeneral;FactionChinaNukeGeneral' \
    -testMapKill 'ChinaCommandCenter,NORMAL,30;ChinaVehicleDozer,EXPLODED,30;Tank_ChinaCommandCenter,NORMAL,30;Tank_ChinaVehicleDozer,EXPLODED,30;Nuke_ChinaCommandCenter,NORMAL,30;Nuke_ChinaVehicleDozer,EXPLODED,30'
check "decided: the start line has four AI players" Decided "^TEST_MAP start .* faction=observer start=0 .* ai=4 difficulty=2$"
check "decided: the local seat observes" Decided \
    "^TEST_MAP slot index=0 player_index=[0-9]+ player_name=player0 faction=FactionObserver controller=human difficulty=- ai=- team=- local=yes$"
for slot in 1 2 3 4; do
    check "decided: AI ${slot} plays" Decided \
        "^TEST_MAP slot index=${slot} player_index=[0-9]+ player_name=player${slot} faction=Faction[A-Za-z]+ controller=computer difficulty=hard ai=AISkirmishPlayer team=- local=no$"
    check "decided: AI ${slot} has a start position" Decided "^TEST_MAP slot_start index=${slot} start=[1-4]$"
done
check "decided: the America AI won" Decided "^TEST_MAP result winner=player1 frame=[0-9]+$"
check "decided: the run ended at the victory with no local objects and passed" Decided \
    "^TEST_MAP ok frames=([3-9][0-9]|[0-9]{3}|[12][0-9]{3}) .* local_objects=0 local_faction=FactionObserver "
check "decided: exit 0" Decided "^exit 0$"

play Draw -testMapFrames 300 -testMapFaction Observer
check "draw: the result" Draw "^TEST_MAP result draw frame=300$"
check "draw: passed with no local objects" Draw "^TEST_MAP ok frames=300 .* local_objects=0 local_faction=FactionObserver "
check "draw: exit 0" Draw "^exit 0$"

echo "${failures} failed"
exit "${failures}"
