#!/usr/bin/env bash
# Headless test (macOS) of Pripyat V3's crawl: the map content of
# scripts/qa/maps/pripyat/crawl.py (its clips and map.ini section, the same as in Pripyat V3.endmap) on the engine's
# ProneStanceUpdate, in a test map made from Tournament Desert (MapsZH.big; nothing of the game is written into the
# repository) with crawl/scripts.json: player0 (America) gets a barracks, the units of the crawl of every skeleton
# (Rangers Crawler and Walker, Defender, Guard, the Infantry general's Mini-Gunner Gunner, Hunter, Rebel, Trooper) and a
# Humvee.
#
# Usage:
#   ./scripts/qa/maps/run-crawl-tests-macos.sh [END.app or GeneralsXZH.app] [end-editor-cli]
#
# The run (seed 1, -noaudio, 1800 frames), the buttons clicked as the control bar sends them (-testMapCommand):
#   - frame 30, before the upgrade: Crawler's "Go Prone" is greyed out (restricted) and the logic refuses the click
#     too (no PRONE at frame 90);
#   - frame 60: the barracks researches "Crawl Drill" (Upgrade_EndCrawlTraining): the button is available, it costs
#     $500, and it is done by frame 1000 (30 s); the button and the production queue's entry of the upgrade show its
#     picture (the queue's comes from the map.ini's Upgrade ButtonImage);
#   - frame 1000: the seven units' "Go Prone" are available; they lie down (PRONE at frame 1080);
#   - frames 1100-1140: two Air Force Rangers force-attack Crawler (lying) and Walker (standing) alike: Crawler loses
#     half the health Walker loses (DamageShare 0.5; a script's unresistable damage is not scaled, as EA's battle plan
#     scalar is not), then a script removes them;
#   - frames 1200-1203: Crawler and Walker are sent 300 to the east: by frame 1350 Crawler went half as far as Walker
#     (SpeedShare 0.5);
#   - 50 s: the lying Rebel crawls to the Humvee and gets in (contained, standing); 56 s: it gets out standing;
#   - frame 1600: Crawler's button is pressed (active) and the click stands it up (no PRONE at frame 1680);
#   - the map's clips are found (-testMapAnimations) and no "[W3D] animation ... not found" names one of them, and
#     the map loads with no INI error.
# Logs: logs/crawl/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds (default 600).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-/Applications/END.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
FRAMES=1800
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/crawl"
LOG_DIR="${PROJECT_ROOT}/logs/crawl"
NAME=CrawlTest
UNITS="Crawler Walker Defender Guard Gunner Hunter Rebel Trooper"
CLIPS="AIRngr_SKL.EPAIRNGR_DN;AIRngr_SKL.EPAIRNGR_CR;NITHnt_SKL.EPNITHNT_ID;NICnsc_SKL.EPNICNSC_AT;NIMsst_SKL.EPNIMSST_DT;UIRgrd_SKL.EPUIRGRD_UP;UITunF_SKL.EPUITUNF_CR"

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
python3 -I "${PROJECT_ROOT}/scripts/qa/maps/pripyat/crawl.py" "${ZH_DATA}" "${GEN_DATA}" "${SOURCE}" \
    > "${SOURCE}/map.ini" 2> "${LOG_DIR}/clips.log" || { echo "crawl.py failed" >&2; exit 100; }
printf 'etg 1\n' > "${PROFILE}/empty.etg"
"${CLI}" --end-map "${SOURCE}/${NAME}.map" "${PROFILE}/empty.etg" "${USER_MAPS}/${NAME}/${NAME}.endmap" \
    > "${LOG_DIR}/end-map.log" 2>&1 || { echo "end-editor-cli --end-map failed" >&2; exit 100; }

COMMANDS="Crawler,Command_EndCrawl,30;Barracks,Command_EndUpgradeCrawlTraining,60"
for unit in ${UNITS}; do
    [[ "${unit}" == Walker ]] || COMMANDS+=";${unit},Command_EndCrawl,1000"
done
COMMANDS+=";Barracks,Command_EndUpgradeCrawlTraining,1001;Crawler,Command_EndCrawl,1600"
( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  GENERALSX_USER_DATA_DIR="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH" \
  perl -e "alarm ${TIMEOUT_SECONDS}; exec @ARGV" ./run.sh -headless -noaudio \
      -testMap "${USER_MAPS}/${NAME}/${NAME}.endmap" -testMapFrames "${FRAMES}" -testMapSeed 1 \
      -testMapFaction FactionAmerica -testMapStart 1 \
      -testMapCommand "${COMMANDS}" -testMapAttack "ShooterA,Crawler,1100,force;ShooterB,Walker,1100,force" \
      -testMapSelect "Crawler,1200;Walker,1202" -testMapMove "1400,720,1201;1400,760,1203" \
      -testMapListObjects "AmericaInfantryRanger;AmericaInfantryMissileDefender;ChinaInfantryRedguard;Infa_ChinaInfantryMiniGunner;ChinaInfantryTankHunter;GLAInfantryRebel;GLAInfantryTunnelDefender" \
      -testMapTrackObjects 10 -testMapAnimations "${CLIPS}" ) > "${LOG_DIR}/play.log" 2>&1
echo "exit $?" >> "${LOG_DIR}/play.log"
LOG="${LOG_DIR}/play.log"

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
command_line() {  # frame, object, button
    grep -a -E "^TEST_MAP command frame=$1 object=$2 button=$3 " "${LOG}" | head -1
}
field() {  # line, name
    sed -n -E "s/.* $2=([^ ]+).*/\\1/p" <<<"$1"
}
grep -a -E "^TEST_MAP (command|ok|error|animation )|not found|ERROR" "${LOG}" | sed 's/^/  /' | head -60

check "the crawl map ran ${FRAMES} frames" "$(grep -a -q -E "^TEST_MAP ok frames=${FRAMES} " "${LOG}"; echo $?)"
check "no TEST_MAP error" "$(! grep -a -q "^TEST_MAP error" "${LOG}"; echo $?)"
check "the crawl is for the first two infantry of all 12 barracks: 24 units" \
    "$(test "$(grep -c '^Object ' "${SOURCE}/map.ini")" = 24; echo $?)"
check "... the Infantry general's Mini-Gunner among them" "$(grep -q '^Object Infa_ChinaInfantryMiniGunner' "${SOURCE}/map.ini"; echo $?)"
check "the map's clips are written (6 skeletons, 36 clips)" "$(test "$(grep -c '\.w3d$' "${LOG_DIR}/clips.log")" = 36; echo $?)"
for clip in ${CLIPS//;/ }; do
    check "${clip} is found" "$(grep -a -q -i -E "^TEST_MAP animation name=${clip} found=yes " "${LOG}"; echo $?)"
done
check "no 'not found' for a crawl clip" "$(! grep -a -q -i -E "animation '[a-z]+_skl\.ep[a-z]+_(dn|up|id|cr|at|dt)' not found" "${LOG}"; echo $?)"

before="$(command_line 30 Crawler Command_EndCrawl)"
check "before the upgrade Go Prone is greyed out" "$(test "$(field "${before}" availability)" = restricted; echo $?)"
upgrade="$(command_line 60 Barracks Command_EndUpgradeCrawlTraining)"
check "the barracks can research Crawl Drill" "$(test "$(field "${upgrade}" availability)" = available; echo $?)"
check "Crawl Drill's button shows its picture (SSAdvancedTraining)" "$(test "$(field "${upgrade}" image)" = SSAdvancedTraining; echo $?)"
check "the production queue shows Crawl Drill's picture too (the map's Upgrade ButtonImage, SSAdvancedTraining, not DefaultUpgrade's placeholder SCTempDefaultInventory)" \
    "$(test "$(field "${upgrade}" upgrade_image)" = SSAdvancedTraining; echo $?)"
after="$(command_line 1000 Crawler Command_EndCrawl)"
check "Crawl Drill costs \$500" "$(test $(( $(field "${upgrade}" money) - $(field "${after}" money) )) = 500; echo $?)"
researched="$(command_line 1001 Barracks Command_EndUpgradeCrawlTraining)"
check "Crawl Drill is done or researched at frame 1001 (the barracks' button says cant_afford, as the game says it of an upgrade it has)" \
    "$(test "$(field "${researched}" availability)" = cant_afford; echo $?)"
for unit in ${UNITS}; do
    [[ "${unit}" == Walker ]] && continue
    line="$(command_line 1000 "${unit}" Command_EndCrawl)"
    check "after the upgrade ${unit}'s Go Prone is available" "$(test "$(field "${line}" availability)" = available; echo $?)"
done
pressed="$(command_line 1600 Crawler Command_EndCrawl)"
check "lying, Crawler's Go Prone is pressed" "$(test "$(field "${pressed}" availability)" = active; echo $?)"

track_line() {  # frame, name
    grep -a -E "^TEST_MAP track_object frame=$1 .* name='$2' " "${LOG}" | head -1
}
prone() {  # frame, name: 0 when PRONE
    grep -q -E "model_conditions=([^ ]*\+)?PRONE(\+|$)" <<<"$(track_line "$1" "$2")"; echo $?
}
check "the click before the upgrade is refused: Crawler is not lying at frame 90" "$(test "$(prone 90 Crawler)" = 1; echo $?)"
for unit in ${UNITS}; do
    [[ "${unit}" == Walker ]] && continue
    check "${unit} lies down (PRONE at frame 1080)" "$(prone 1080 "${unit}")"
done
check "Walker, not clicked, stands (no PRONE at frame 1080)" "$(test "$(prone 1080 Walker)" = 1; echo $?)"

health_at() {  # frame, name
    field "$(track_line "$1" "$2")" health
}
crawler_lost="$(python3 -c "print($(health_at 1100 Crawler) - $(health_at 1200 Crawler))")"
walker_lost="$(python3 -c "print($(health_at 1100 Walker) - $(health_at 1200 Walker))")"
echo "  shot at in the same way from frame 1100 to 1140, Crawler lost ${crawler_lost}, Walker ${walker_lost} health"
check "lying, Crawler loses half the health Walker loses to the same fire" \
    "$(python3 -c "import sys; sys.exit(0 if ${walker_lost} > 0 and abs(${crawler_lost} * 2 - ${walker_lost}) < 0.01 else 1)"; echo $?)"
x_at() {  # frame, name
    field "$(track_line "$1" "$2")" x
}
crawled="$(python3 -c "print($(x_at 1350 Crawler) - $(x_at 1200 Crawler))")"
walked="$(python3 -c "print($(x_at 1350 Walker) - $(x_at 1200 Walker))")"
echo "  in 150 frames Crawler went ${crawled}, Walker ${walked}"
check "lying, Crawler goes half as far as Walker (0.4 .. 0.6 of it)" \
    "$(python3 -c "import sys; sys.exit(0 if ${walked} > 20 and 0.4 <= ${crawled} / ${walked} <= 0.6 else 1)"; echo $?)"
board="$(track_line 1620 Rebel)"
check "the Rebel got into the Humvee standing (contained, no PRONE at frame 1620)" \
    "$(test "$(field "${board}" contained)" = yes && test "$(prone 1620 Rebel)" = 1; echo $?)"
leave="$(track_line 1760 Rebel)"
check "the Rebel got out standing (not contained, no PRONE at frame 1760)" \
    "$(test "$(field "${leave}" contained)" = no && test "$(prone 1760 Rebel)" = 1; echo $?)"
check "the second click stands Crawler up (no PRONE at frame 1680)" "$(test "$(prone 1680 Crawler)" = 1; echo $?)"

echo "Failed checks: ${fail}"
exit "${fail}"
