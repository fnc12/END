#!/usr/bin/env bash
# Headless test of the map features for map makers (macOS): ColorTint in a map.ini, the oil
# derrick income script actions with their on-screen display and the model condition script actions,
# and the map objects, waypoints and time of day add_map_scripts.py writes.
#
# Usage:
#   ./scripts/qa/maps/run-map-scripting-tests-macos.sh [GeneralsXZH.app]
#
# Builds two test maps in a throwaway profile's user Maps folder from a stock map of the game's
# MapsZH.big (Tournament Desert; nothing from the game is written into the repository) with
# add_map_scripts.py: the scripts of oil-income-tint/scripts.json and its map.ini, and a baseline
# with the Setup script only. Each is run with
#   run.sh -headless -testMap <map> -testMapFrames 2430 -testMapSeed 1
# and the TEST_MAP lines are checked:
#   - ColorTint: the stock TechOilDerrick overridden by map.ini and the reskin HormuzOilDerrick
#     carry their tints (color_tint lines);
#   - income: player0 owns two derricks (200 every 12 s; the reskin counts as a TechOilDerrick)
#     and a black market (20 every 2 s). The actions write the live deposit table, one value per
#     type for everyone (END-TRIGGERS-DESIGN.md 8.2): in the test map the derricks pay 250 percent of
#     their INI amount from 31 s and 300 from 63 s (an amount replaces the percent), the black
#     market 50 from 63 s. Over 2430 frames (81 s) that is 2 * (2 * 200 + 3 * 500 + 300) + 31 * 20
#     + 9 * 50 = 5470 earned, against 2 * 6 * 200 + 40 * 20 = 3200 without the actions;
#   - display: the income display of TechOilDerrick shows 300 (200 in the baseline);
#   - the live deposit table: TechOilDerrick and its reskin 300, GLABlackMarket 50 (INI 200 and 20).
#   - model conditions (model-condition/scripts.json, 15/12/2026): NAMED_SET_MODEL_CONDITION and
#     TEAM_SET_MODEL_CONDITION set and clear a model condition flag of units (what a map's dance or pose
#     ConditionState waits for); the TEST_MAP track_object lines (-testMapTrackObjects 30) carry the flags:
#     DancerA (a Ranger) has USER_1 from 2 s, both have USER_2 from 3 s, DancerA loses USER_1 at 5 s, and an
#     unknown name changes nothing.
#   - map objects and waypoints (map-waypoints/scripts.json, 16/12/2026): add_map_scripts.py's "objects" puts a Ranger
#     of player0 at 860,1200 into the map's ObjectsList, "waypoints" a waypoint WalkHere at 1000,1300 that
#     MOVE_NAMED_UNIT_TO walks a spawned Ranger to (x about 1000 at 10 s), and "timeOfDay" 3 is the map's
#     GlobalLighting time of day.
# Logs: logs/map-scripting/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds per run (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=${FRAMES:-2430}
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/oil-income-tint"
LOG_DIR="${PROJECT_ROOT}/logs/map-scripting"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I -c 'import json, sys; json.dump([s for s in json.load(open(sys.argv[1])) if s["name"] == "Setup"], open(sys.argv[2], "w"))' \
    "${TEST_DIR}/scripts.json" "${PROFILE}/baseline.json"

make_map() {  # name, scripts json
    mkdir -p "${USER_MAPS}/$1"
    python3 -I "${TOOL}" "${PROFILE}/stock.map" "${USER_MAPS}/$1/$1.map" "$2" || exit 100
    cp "${TEST_DIR}/map.ini" "${USER_MAPS}/$1/map.ini"
}
make_map OilIncomeTest "${TEST_DIR}/scripts.json"
make_map OilIncomeBaseline "${PROFILE}/baseline.json"
make_map ModelConditionTest "${PROJECT_ROOT}/scripts/qa/maps/model-condition/scripts.json"
make_map WaypointTest "${PROJECT_ROOT}/scripts/qa/maps/map-waypoints/scripts.json"

play() {  # map name [frames [more game arguments]] -> log
    local log="${LOG_DIR}/$1.log"
    local map="$1"
    local frames="${2:-${FRAMES}}"
    shift
    shift || true
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -testMap "${map}" -testMapFrames "${frames}" -testMapSeed 1 "$@" ) \
      > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}

fail=0
check() {  # description, log, extended regex that one TEST_MAP line must match
    if grep -a -E -q "$3" "$2"; then
        echo "PASS  $1"
    else
        echo "FAIL  $1 (no line matching: $3)"
        fail=$((fail + 1))
    fi
}

for map in OilIncomeTest OilIncomeBaseline; do
    play "${map}"
    log="${LOG_DIR}/${map}.log"
    grep -a "^TEST_MAP" "${log}" | sed "s/^/  ${map}: /"
    check "${map}: the map ran" "${log}" "^TEST_MAP ok frames=${FRAMES} "
    check "${map}: ColorTint of the overridden TechOilDerrick" "${log}" \
        "^TEST_MAP color_tint object=TechOilDerrick drawables=[1-9][0-9]* R=1\.000 G=0\.400 B=0\.400$"
    check "${map}: ColorTint of the reskin HormuzOilDerrick" "${log}" \
        "^TEST_MAP color_tint object=HormuzOilDerrick drawables=1 R=0\.300 G=0\.300 B=1\.000$"
done

check "income actions: player0 earned 5470" "${LOG_DIR}/OilIncomeTest.log" "^TEST_MAP player index=[0-9]+ name='player0' money=[0-9]+ earned=5470$"
check "income display: 300" "${LOG_DIR}/OilIncomeTest.log" "^TEST_MAP oil_income_display type='TechOilDerrick' text='Oil income:' income=300$"
check "deposit table: TechOilDerrick 300" "${LOG_DIR}/OilIncomeTest.log" "^TEST_MAP deposit_amount type=TechOilDerrick amount=300 ini=200$"
check "deposit table: the reskin HormuzOilDerrick 300" "${LOG_DIR}/OilIncomeTest.log" "^TEST_MAP deposit_amount type=HormuzOilDerrick amount=300 ini=200$"
check "deposit table: GLABlackMarket 50" "${LOG_DIR}/OilIncomeTest.log" "^TEST_MAP deposit_amount type=GLABlackMarket amount=50 ini=20$"
check "baseline: player0 earned 3200" "${LOG_DIR}/OilIncomeBaseline.log" "^TEST_MAP player index=[0-9]+ name='player0' money=[0-9]+ earned=3200$"
check "baseline display: 200" "${LOG_DIR}/OilIncomeBaseline.log" "^TEST_MAP oil_income_display type='TechOilDerrick' text='Oil income:' income=200$"
check "baseline deposit table: TechOilDerrick 200" "${LOG_DIR}/OilIncomeBaseline.log" "^TEST_MAP deposit_amount type=TechOilDerrick amount=200 ini=200$"

play ModelConditionTest 240 -testMapListObjects 'AmericaInfantryRanger;AmericaInfantryMissileDefender' -testMapTrackObjects 30
log="${LOG_DIR}/ModelConditionTest.log"
grep -a "^TEST_MAP track_object" "${log}" | sed "s/^/  ModelConditionTest: /"
check "ModelConditionTest: the map ran" "${log}" "^TEST_MAP ok frames=240 "
check "model conditions: none at first" "${log}" \
    "^TEST_MAP track_object frame=30 .*template=AmericaInfantryRanger .* model_conditions=-$"
check "model conditions: DancerA has USER_1 after 2 s" "${log}" \
    "^TEST_MAP track_object frame=90 .*template=AmericaInfantryRanger .* model_conditions=USER_1$"
check "model conditions: the team's units have USER_2 after 3 s" "${log}" \
    "^TEST_MAP track_object frame=120 .*template=AmericaInfantryRanger .* model_conditions=USER_1\+USER_2$"
check "model conditions: DancerB has USER_2 only" "${log}" \
    "^TEST_MAP track_object frame=120 .*template=AmericaInfantryMissileDefender .* model_conditions=USER_2$"
check "model conditions: DancerA lost USER_1 at 5 s" "${log}" \
    "^TEST_MAP track_object frame=180 .*template=AmericaInfantryRanger .* model_conditions=USER_2$"
check "model conditions: an unknown name changes nothing" "${log}" \
    "^TEST_MAP track_object frame=210 .*template=AmericaInfantryMissileDefender .* model_conditions=USER_2$"

play WaypointTest 330 -testMapListObjects 'AmericaInfantryRanger' -testMapTrackObjects 30
log="${LOG_DIR}/WaypointTest.log"
python3 -I -c 'import struct, sys; sys.path.insert(0, sys.argv[1]); import add_map_scripts as a
c = a.Chunky(a.load_map(sys.argv[2])); h, d, e = c.find("GlobalLighting", 0, len(c.body))
print("TEST_MAP time_of_day=%d" % struct.unpack_from("<i", c.body, d)[0])' "$(dirname "${TOOL}")" "${USER_MAPS}/WaypointTest/WaypointTest.map" >> "${log}"
grep -a "^TEST_MAP track_object\|^TEST_MAP time_of_day" "${log}" | sed "s/^/  WaypointTest: /"
check "WaypointTest: the map ran" "${log}" "^TEST_MAP ok frames=330 "
check "map objects: the placed Ranger is player0's, at 860,1200" "${log}" \
    "^TEST_MAP track_object frame=30 .*template=AmericaInfantryRanger player_name='player0' x=860\.5 y=1200\.5 "
check "waypoints: the spawned Ranger walked to WalkHere (1000,1300)" "${log}" \
    "^TEST_MAP track_object frame=300 .*template=AmericaInfantryRanger player_name='player0' x=(99[5-9]|100[0-5])\.[0-9] y=1300\.[0-9] "
check "time of day: the map starts in the evening (3)" "${log}" "^TEST_MAP time_of_day=3$"

echo "failed checks: ${fail}"
exit "${fail}"
