#!/usr/bin/env bash
# Headless tests (macOS) of the sandworm's swallow (docs/WORKDIR/planning/END-SANDWORM-PLAN.md 4.2, 10).
#
# Usage:
#   ./scripts/qa/maps/run-sandworm-map-tests-macos.sh [GeneralsXZH.app]
#
# sandworm/swallow-test.json places units of the game's INI on Tournament Desert (MapsZH.big; nothing from the game is
# written into the repository) with END's shipyard map.ini (scripts/qa/maps/shipyard/map.ini, END's own ships): a
# Ranger, a Humvee with two riders, a Chinook landed to unload, a Raptor parked on its Airfield and an Overlord with its
# gattling cannon. The game plays it headless twice and kills those five at the same frames (-testMapKill), SWALLOWED
# and then NORMAL, every object tracked (-testMapTrackObjects) and every sound logged (-testMapAudioLog);
# sandworm/check_swallow.py checks:
# - swallowed: every victim, riders and cannon included, is gone and no new object appears anywhere (no wreck, body,
#   pilot or debris); the infantry say their own death line, the vehicles play the crunch;
# - normal: each unit leaves its remains as before, and no crunch;
# - the content test (-testMapSwallowModules): every infantry, vehicle and portable structure template the game knows,
#   END's ships of the map.ini included, has its DestroyDie for SWALLOWED (Data\INI\EndSwallowedModules.ini), every
#   vehicle its crunch.
# Logs: logs/sandworm/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=900
TRACK_FRAMES=10
LANDED_FRAME=370  # the Chinook stands on the ground to unload (swallow-test.json)
KILL_FRAME=780  # the Raptor is parked, the Overlord has its cannon
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
LOG_DIR="${PROJECT_ROOT}/logs/sandworm"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
MAP_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps/SandwormSwallowTest"
mkdir -p "${MAP_DIR}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${MAP_DIR}/SandwormSwallowTest.map" \
    "${PROJECT_ROOT}/scripts/qa/maps/sandworm/swallow-test.json" || exit 100
cp "${PROJECT_ROOT}/scripts/qa/maps/shipyard/map.ini" "${MAP_DIR}/map.ini"

play() {  # log name, death type, more game arguments
    local log="${LOG_DIR}/$1.log"
    local death="$2"
    shift 2
    local kills="SwHelicopter,${death},${LANDED_FRAME};SwRanger,${death},${KILL_FRAME};SwHumvee,${death},${KILL_FRAME}"
    kills="${kills};SwOverlord,${death},${KILL_FRAME};AmericaJetRaptor,${death},${KILL_FRAME}"
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap SandwormSwallowTest -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapAI 0 \
          -testMapBuild "SwAirfield,Command_ConstructAmericaJetRaptor,30" -testMapKill "${kills}" \
          -testMapListObjects '*' -testMapTrackObjects "${TRACK_FRAMES}" -testMapAudioLog "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}
play Swallowed SWALLOWED -testMapSwallowModules
play Normal NORMAL

python3 -I "${PROJECT_ROOT}/scripts/qa/maps/sandworm/check_swallow.py" "${LOG_DIR}/Swallowed.log" "${LOG_DIR}/Normal.log" \
    "${TRACK_FRAMES}"
