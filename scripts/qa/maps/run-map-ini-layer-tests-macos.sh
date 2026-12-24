#!/usr/bin/env bash
# Headless test (macOS) of the map INI layer (docs/WORKDIR/planning/END-SANDWORM-PLAN.md 3.6): a map's INI changes the
# game's definitions for its own game only.
#
# Usage:
#   ./scripts/qa/maps/run-map-ini-layer-tests-macos.sh [GeneralsXZH.app or END.app]
#
# Two test maps from Tournament Desert (MapsZH.big; nothing of the game is written into the repository), each with a
# named Ranger of the local player (map-ini-layer/objects.json):
#   - MapIniLayerTest has map-ini-layer/map.ini: the game's AmericaInfantryRanger gets a die module (AddModule
#     CreateObjectDie, a $200 crate at any death) and the game's HumanArmor takes a quarter of small arms damage;
#   - MapIniLayerPlain has no map.ini.
# Both are played headless (seed 1) in one process (-testMapThen: the game data cleared between them as leaving a game
# clears it), the Ranger killed at the same frame in each (-testMapKill), then MapIniLayerPlain alone. Checked:
#   - on the test map the Ranger has one behavior module more and its armor's small arms share is 0.25 (-testMapObject),
#     and its death leaves the crate;
#   - on the plain map after it the Ranger is the game's again (its module count and armor as on the plain map alone)
#     and its death leaves no crate;
#   - the plain map's logic CRC after the test map equals that of the plain map alone.
# Logs: logs/map-ini-layer/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=150
KILL_FRAME=60
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/map-ini-layer"
LOG_DIR="${PROJECT_ROOT}/logs/map-ini-layer"
CRATE=200DollarCrate

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}/MapIniLayerTest" "${USER_MAPS}/MapIniLayerPlain" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
for map in MapIniLayerTest MapIniLayerPlain; do
    python3 -I "${TOOL}" "${PROFILE}/stock.map" "${USER_MAPS}/${map}/${map}.map" "${TEST_DIR}/objects.json" || exit 100
done
cp "${TEST_DIR}/map.ini" "${USER_MAPS}/MapIniLayerTest/map.ini"

play() {  # log name, game arguments
    local log="${LOG_DIR}/$1.log"
    shift
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      GENERALSX_USER_DATA_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          "$@" -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapAI 0 -testMapKill "LayerRanger,NORMAL,${KILL_FRAME}" \
          -testMapListObjects "${CRATE}" -testMapObject AmericaInfantryRanger ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}

# The lines of one map of a run: from its start to the next map's ("TEST_MAP then").
part() {  # log, 1 (first map) or 2 (the map after it)
    awk -v want="$2" 'BEGIN { part = 1 } /^TEST_MAP then map=/ { part = 2 } part == want' "$1"
}

field() {  # lines, line prefix, field name: the field's value in the first line with that prefix
    grep -a -m1 -E "^$2" <<<"$1" | tr ' ' '\n' | sed -n "s/^$3=//p"
}

play test-then-plain -testMap MapIniLayerTest -testMapThen MapIniLayerPlain
play plain-alone -testMap MapIniLayerPlain
for log in test-then-plain plain-alone; do
    grep -a -E "^TEST_MAP (then|kill|object |list_object|ok|error|logic_crc)" "${LOG_DIR}/${log}.log" | sed "s/^/  ${log}: /"
done

with_map="$(part "${LOG_DIR}/test-then-plain.log" 1)"
after_map="$(part "${LOG_DIR}/test-then-plain.log" 2)"
alone="$(cat "${LOG_DIR}/plain-alone.log")"

for lines_name in with_map after_map alone; do
    lines="${!lines_name}"
    check "${lines_name}: the map ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " <<<"${lines}"; echo $?)"
    check "${lines_name}: the Ranger was killed" \
        "$(grep -a -q -E "^TEST_MAP kill frame=${KILL_FRAME} name=LayerRanger .* template=AmericaInfantryRanger death=NORMAL$" <<<"${lines}"; echo $?)"
done

modules_alone="$(field "${alone}" "TEST_MAP object AmericaInfantryRanger " behavior_modules)"
modules_with="$(field "${with_map}" "TEST_MAP object AmericaInfantryRanger " behavior_modules)"
modules_after="$(field "${after_map}" "TEST_MAP object AmericaInfantryRanger " behavior_modules)"
armor_alone="$(field "${alone}" "TEST_MAP object AmericaInfantryRanger " small_arms_damage)"
armor_with="$(field "${with_map}" "TEST_MAP object AmericaInfantryRanger " small_arms_damage)"
armor_after="$(field "${after_map}" "TEST_MAP object AmericaInfantryRanger " small_arms_damage)"
echo "  behavior modules: alone=${modules_alone} with the map=${modules_with} after it=${modules_after}"
echo "  small arms damage: alone=${armor_alone} with the map=${armor_with} after it=${armor_after}"

check "with the map: the Ranger has the map's die module (one behavior module more)" \
    "$([[ -n "${modules_alone}" && "${modules_with}" == "$((modules_alone + 1))" ]]; echo $?)"
check "with the map: its armor takes a quarter of small arms damage" "$([[ "${armor_with}" == 0.250 ]]; echo $?)"
check "with the map: its death left the crate" \
    "$(grep -a -q -E "^TEST_MAP list_object .* template=${CRATE} " <<<"${with_map}"; echo $?)"
check "after the map: the Ranger has the game's modules" "$([[ -n "${modules_after}" && "${modules_after}" == "${modules_alone}" ]]; echo $?)"
check "after the map: its armor is the game's" "$([[ "${armor_alone}" == 1.000 && "${armor_after}" == "${armor_alone}" ]]; echo $?)"
check "after the map: its death left no crate" "$(! grep -a -q -E "^TEST_MAP list_object .* template=${CRATE} " <<<"${after_map}"; echo $?)"
check "alone: no crate" "$(! grep -a -q -E "^TEST_MAP list_object .* template=${CRATE} " <<<"${alone}"; echo $?)"

crc_after="$(grep -a -E "^TEST_MAP logic_crc " <<<"${after_map}" | tail -1)"
crc_alone="$(grep -a -E "^TEST_MAP logic_crc " <<<"${alone}" | tail -1)"
check "after the map: the plain map's logic CRC equals that of the plain map alone (${crc_alone:-none})" \
    "$([[ -n "${crc_alone}" && "${crc_after}" == "${crc_alone}" ]]; echo $?)"

echo "map INI layer tests: ${fail} failed"
exit "${fail}"
