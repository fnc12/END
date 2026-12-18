#!/usr/bin/env bash
# Headless test (macOS) of the owner's playtest of 18.12 on Pripyat V3: "a lying unit cannot be run over by a tank".
# The map content of scripts/qa/maps/pripyat/crawl.py on the engine's ProneStanceUpdate, in a test map made from
# Tournament Desert (MapsZH.big) with crawl/crush.json: player0 researches "Crawl Drill", its Rangers DozerLying and
# TankLying lie down (frame 1000), at 35 s (frame 1050) they and two standing Rangers (DozerStanding, TankStanding)
# are given to the computer player1, and right after it (frames 1053-1059) player0's two Dozers (unarmed: only a
# crush kills) and two Crusaders are sent through them, one Ranger each (sent before the handover, a vehicle plans
# its path around its own player's units). All four must be crushed (dead by frame 1400), the lying ones as the
# standing ones; the Crusaders' Rangers die at one blow from 150 health or more (a crush, not the tank's shells).
#
# Usage:
#   ./scripts/qa/maps/run-crawl-crush-test-macos.sh [END.app or GeneralsXZH.app] [end-editor-cli]
# Logs: logs/crawl-crush/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds (default 600).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-/Applications/END.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
FRAMES=1500
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/crawl"
LOG_DIR="${PROJECT_ROOT}/logs/crawl-crush"
NAME=CrawlCrushTest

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
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${SOURCE}/${NAME}.map" "${TEST_DIR}/crush.json" || exit 100
python3 -I "${PROJECT_ROOT}/scripts/qa/maps/pripyat/crawl.py" "${ZH_DATA}" "${GEN_DATA}" "${SOURCE}" \
    > "${SOURCE}/map.ini" 2> "${LOG_DIR}/clips.log" || { echo "crawl.py failed" >&2; exit 100; }
printf 'etg 1\n' > "${PROFILE}/empty.etg"
"${CLI}" --end-map "${SOURCE}/${NAME}.map" "${PROFILE}/empty.etg" "${USER_MAPS}/${NAME}/${NAME}.endmap" \
    > "${LOG_DIR}/end-map.log" 2>&1 || { echo "end-editor-cli --end-map failed" >&2; exit 100; }

( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  GENERALSX_USER_DATA_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH" \
  perl -e "alarm ${TIMEOUT_SECONDS}; exec @ARGV" ./run.sh -headless -noaudio \
      -testMap "${USER_MAPS}/${NAME}/${NAME}.endmap" -testMapFrames "${FRAMES}" -testMapSeed 1 \
      -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 1 -testMapAIStart 2 -testMapAIDifficulty easy \
      -testMapCommand "Barracks,Command_EndUpgradeCrawlTraining,60;DozerLying,Command_EndCrawl,1000;TankLying,Command_EndCrawl,1000" \
      -testMapSelect "DozerA,1052;DozerB,1054;TankA,1056;TankB,1058" \
      -testMapMove "1250,800,1053;1250,480,1055;1250,720,1057;1250,560,1059" \
      -testMapListObjects "AmericaInfantryRanger;AmericaVehicleDozer;AmericaTankCrusader" -testMapTrackObjects 10 ) > "${LOG_DIR}/play.log" 2>&1
echo "exit $?" >> "${LOG_DIR}/play.log"
LOG="${LOG_DIR}/play.log"

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
track_line() {  # frame, name
    grep -a -E "^TEST_MAP track_object frame=$1 .* name='$2' " "${LOG}" | head -1
}
grep -a -E "^TEST_MAP (command|ok|error)|ERROR" "${LOG}" | sed 's/^/  /' | head -20
for frame in 1080 1200 1250 1300 1350 1400; do
    for name in DozerLying DozerStanding TankLying TankStanding DozerA DozerB TankA TankB; do
        line="$(track_line "${frame}" "${name}")"
        [[ -n "${line}" ]] && echo "  ${frame} ${name}: $(sed -E 's/.* player_name=([^ ]+) x=([^ ]+) y=([^ ]+) .* health=([^ ]+) .* model_conditions=(.*)/\1 x=\2 y=\3 health=\4 \5/' <<<"${line}")"
    done
done

check "the crush map ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " "${LOG}"; echo $?)"
check "no TEST_MAP error" "$(! grep -a -q "^TEST_MAP error" "${LOG}"; echo $?)"
prone() {  # frame, name: 0 when PRONE
    grep -q -E "model_conditions=([^ ]*\+)?PRONE(\+|$)" <<<"$(track_line "$1" "$2")"; echo $?
}
dead() {  # name: 0 when dead (health 0, DYING) at frame 1400
    grep -q -E "health=0\.0 .*model_conditions=([^ ]*\+)?DYING(\+|$)" <<<"$(track_line 1400 "$1")"; echo $?
}
for name in DozerLying TankLying; do
    check "${name} lies down (PRONE at frame 1080)" "$(prone 1080 "${name}")"
done
for name in DozerStanding TankStanding; do
    check "${name} stands (no PRONE at frame 1080)" "$(test "$(prone 1080 "${name}")" = 1; echo $?)"
done
for name in DozerLying DozerStanding TankLying TankStanding; do
    check "${name} belongs to player1 at frame 1080" "$(track_line 1080 "${name}" | grep -q "player_name='player1'"; echo $?)"
done
check "the Dozer crushes the standing Ranger (dead at frame 1400)" "$(dead DozerStanding)"
check "the Dozer crushes the lying Ranger (dead at frame 1400)" "$(dead DozerLying)"
check "the Crusader crushes the standing Ranger (dead at frame 1400)" "$(dead TankStanding)"
check "the Crusader crushes the lying Ranger (dead at frame 1400)" "$(dead TankLying)"
last_health() {  # name: its health in the last report before it died
    grep -a -E "^TEST_MAP track_object .* name='$1' " "${LOG}" | sed -n -E "s/.* health=([^ ]+) .*/\1/p" | grep -v '^0\.0$' | tail -1
}
for name in TankStanding TankLying; do
    check "${name} dies at one blow, from 150 health or more (a crush; the Crusader's shells do not kill that fast)" \
        "$(python3 -c "import sys; sys.exit(0 if $(last_health "${name}") >= 150 else 1)"; echo $?)"
done

echo "Failed checks: ${fail}"
exit "${fail}"
