#!/usr/bin/env bash
# Headless test (macOS) of a map-defined upgrade's picture: a test map made from Tournament Desert (MapsZH.big;
# nothing of the game is written into the repository) with map-upgrade-image/scripts.json (player0, America, gets a
# barracks) and a map.ini that defines the player upgrade Upgrade_EndTestPicture (ButtonImage SSAdvancedTraining) and
# puts its button Command_EndUpgradeTestPicture into slot 9 of the game's AmericaBarracksCommandSet.
#
# Usage:
#   ./scripts/qa/maps/run-map-upgrade-image-test-macos.sh [END.app or GeneralsXZH.app] [end-editor-cli]
#
# The run (seed 1, -noaudio, 300 frames): at frame 60 the barracks researches the upgrade (-testMapBuild with the
# upgrade's button, the click as the control bar sends it: MSG_QUEUE_UPGRADE); after the last frame the barracks'
# production queue (-testMapListObjects) holds the upgrade, still researched (BuildTime 60 s), at its price ($100)
# and with the picture the control bar's queue shows: the map.ini's Upgrade ButtonImage, not DefaultUpgrade's
# placeholder SCTempDefaultInventory (owner's playtest: a map's upgrade in the queue showed the placeholder).
# Logs: logs/map-upgrade-image/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-/Applications/END.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=300
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/map-upgrade-image"
LOG_DIR="${PROJECT_ROOT}/logs/map-upgrade-image"
NAME=MapUpgradeImageTest
UPGRADE=Upgrade_EndTestPicture
BUTTON=Command_EndUpgradeTestPicture
PICTURE=SSAdvancedTraining

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
SOURCE="${PROFILE}/source/${NAME}"
mkdir -p "${USER_MAPS}/${NAME}" "${LOG_DIR}" "${SOURCE}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${SOURCE}/${NAME}.map" "${TEST_DIR}/scripts.json" || exit 100
python3 -I "${TOOL}" --extract "${ZH_DATA}/INIZH.big" 'Data\INI\CommandSet.ini' "${PROFILE}/CommandSet.ini" \
    || { echo "could not read CommandSet.ini from INIZH.big" >&2; exit 100; }

# The map.ini: the upgrade, its button and the game's barracks command set with the button added in its free slot 9
# (a map's CommandSet replaces the game's whole set).
barracks_set="$(awk '/^CommandSet AmericaBarracksCommandSet[[:space:]]*$/ { inside = 1; next }
    inside && /^End/ { exit }
    inside && /=/ { gsub(/\r/, ""); print }' "${PROFILE}/CommandSet.ini")"
[[ -n "${barracks_set}" ]] || { echo "no AmericaBarracksCommandSet in CommandSet.ini" >&2; exit 100; }
grep -q -E '^[[:space:]]*9[[:space:]]*=' <<<"${barracks_set}" && { echo "slot 9 of AmericaBarracksCommandSet is taken" >&2; exit 100; }
{
    printf 'Upgrade %s\n  Type = PLAYER\n  BuildTime = 60.0\n  BuildCost = 100\n  ButtonImage = %s\nEnd\n\n' "${UPGRADE}" "${PICTURE}"
    printf 'CommandButton %s\n  Command = PLAYER_UPGRADE\n  Upgrade = %s\n  ButtonImage = %s\n  ButtonBorderType = UPGRADE\nEnd\n\n' \
        "${BUTTON}" "${UPGRADE}" "${PICTURE}"
    printf 'CommandSet AmericaBarracksCommandSet\n%s\n  9 = %s\nEnd\n' "${barracks_set}" "${BUTTON}"
} > "${SOURCE}/map.ini"
printf 'etg 1\n' > "${PROFILE}/empty.etg"
"${CLI}" --end-map "${SOURCE}/${NAME}.map" "${PROFILE}/empty.etg" "${USER_MAPS}/${NAME}/${NAME}.endmap" \
    > "${LOG_DIR}/end-map.log" 2>&1 || { echo "end-editor-cli --end-map failed" >&2; exit 100; }

( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  GENERALSX_USER_DATA_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH" \
  "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
      -testMap "${USER_MAPS}/${NAME}/${NAME}.endmap" -testMapFrames "${FRAMES}" -testMapSeed 1 \
      -testMapFaction FactionAmerica -testMapStart 1 \
      -testMapBuild "Barracks,${BUTTON},60" -testMapListObjects AmericaBarracks ) > "${LOG_DIR}/play.log" 2>&1
echo "exit $?" >> "${LOG_DIR}/play.log"
LOG="${LOG_DIR}/play.log"

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
field() {  # line, name
    sed -n -E "s/.* $2=([^ ]+).*/\\1/p" <<<"$1"
}
grep -a -E "^TEST_MAP (build|list_production|ok|error)|ERROR" "${LOG}" | sed 's/^/  /' | head -20

check "the map ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " "${LOG}"; echo $?)"
check "no TEST_MAP error" "$(! grep -a -q "^TEST_MAP error" "${LOG}"; echo $?)"
build="$(grep -a -E "^TEST_MAP build frame=60 .* button=${BUTTON} " "${LOG}" | head -1)"
check "the click on the upgrade's button is taken (upgrade=${UPGRADE} affordable=yes can_make=ok)" \
    "$(test "$(field "${build}" upgrade)" = "${UPGRADE}" && test "$(field "${build}" affordable)" = yes \
        && test "$(field "${build}" can_make)" = ok; echo $?)"
queued="$(grep -a -E "^TEST_MAP list_production .* upgrade=${UPGRADE} " "${LOG}" | head -1)"
check "the barracks' production queue holds the upgrade at its price (\$100)" "$(test "$(field "${queued}" cost)" = 100; echo $?)"
check "the production queue shows the upgrade's picture (the map's Upgrade ButtonImage, ${PICTURE}, not DefaultUpgrade's placeholder SCTempDefaultInventory)" \
    "$(test "$(field "${queued}" image)" = "${PICTURE}"; echo $?)"

echo "Failed checks: ${fail}"
exit "${fail}"
