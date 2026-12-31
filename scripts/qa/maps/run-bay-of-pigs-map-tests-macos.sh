#!/usr/bin/env bash
# Headless test (macOS) of the 6-player skirmish map "Bay of Pigs" (scripts/qa/maps/bay_of_pigs/build_bay_of_pigs_map.py,
# the owner's design of 13/12/2026, version 2 traced from Red Alert 2's map of that name; built the way "Straight to
# Hormuz" is).
#
# Usage:
#   ./scripts/qa/maps/run-bay-of-pigs-map-tests-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# 1. build_bay_of_pigs_map.py makes the map with the END Editor's agent commands only, into a throwaway profile's user
#    Maps folder (<Maps>/Bay of Pigs/Bay of Pigs.endmap). ../hormuz/check_base_areas.py reads it back: every start's base
#    area (InnerPerimeter<n>) is buildable (nothing in it blocks a building, the ground flat enough). The map's strings
#    have no literal \n, every MAP: label of its INI is one of its strings, every countdown has its label.
# 2. The game plays it headless (seed 1, -noaudio); bay_of_pigs/check_map.py checks the TEST_MAP lines:
#    - BayOfPigsLoad (900 frames, five computer players): six start positions, the trigger set (no trigger) runs, a derrick
#      pays a fixed $200 and no oil income is shown on screen, 8 shipyards, 26 derricks, 2 Reinforcement Pads, 16 bunkers
#      and 2 Tech Hospitals, all the neutral player's; every bunker on flat ground and one at the foot of every ramp up a
#      plateau with derricks; the hospitals (one on each big central plateau) and the pads point symmetric round the
#      middle, facings too; no fountain and no EuroHighrise2 (the owner's playtest of 15/12/2026);
#      the plateaus' buildings and derricks on their tops; the pathfinder's cells every 25 units: a ship (a channel 175
#      wide or more) sails from every shipyard's water to the water off every base, and on foot every start reaches
#      every other, the city square and each plateau (up its ramp). The builder itself refuses a map with a model whose
#      largest part has no texture (as the editor reads it).
#    - BayOfPigsCoast (the coast's cells at full resolution): an amphibious unit can land round every base.
#    - BayOfPigsSail (a test copy, check_map.py scripts sail): an indestructible battleship on each of the 8 shipyards'
#      water sails out to the open sea and round the island (move orders to the waypoints "Sea <n>" off each base and
#      "Sea <n>-<m>" off each bay's mouth, 50 s apart) to the sea off the base farthest from it, all at once (the
#      real pathfinder and locomotor), and stays on the water.
#    - BayOfPigsSailDirect (a test copy, check_map.py scripts sail-direct): the same ships, each ordered once straight
#      to its route's last waypoint across the island (a player's single click), all arrive. Before 14/12/2026 a ship
#      got no hierarchical path (Pathfinder::processHierarchicalCell took the ground's zones), its cell by cell search
#      round the island ran out of the pathfinder's cells and it stopped at the nearest coast: 1 of 8 arrived.
#    - BayOfPigsCapture (a test copy): the local player's Black Lotus captures a city shipyard.
#    - BayOfPigsAllyCapture (a test copy, check_map.py scripts ally-capture; the owner's playtest of 15/12/2026): the
#      computer player1 is the local player's ally (an Easy computer at start 6 the enemy of both), its two Red Guards
#      are ordered to capture the neutral ShipyardCity2 (as its capture hunt chose it in the playtest), the local
#      player's Black Lotus captures it while they walk (tracked every frame): they never begin to capture their
#      ally's shipyard. Before: they reached it, began (using_ability=yes, the EVA warning) and gave up the next frame
#      (SpecialAbilityUpdate stopped only when its own team owned the target).
#    - BayOfPigsCoastSail (a test copy, check_map.py scripts coast-sail; the owner's playtest of 15/12/2026): four
#      indestructible gunboats, each ordered once round a corner of the island (the routes his replay's ships took along
#      the coasts), all arrive and none sails with its centre within 15 of dry ground (the builder's heights). Before:
#      0 to 7 from it, on the beach (the pathfinder took a ship as a point on any cell with a corner under water).
#    - BayOfPigsShipHunt (a test copy, check_map.py scripts ship-hunt; the same playtest): a computer gunboat at the
#      mouth of the bay between bases 1 and 2 hunts; the local player's targets are an indestructible tank inland of
#      that bay's end (out of the gunboat's reach from any water) and an indestructible gunboat on the open sea. It goes
#      for the gunboat and never sails into the bay. Before: it sailed to the bay's end towards the tank and waited.
#    - BayOfPigsShoreAttack (a test copy, check_map.py scripts shore-attack; the owner's playtest of 17/12/2026): a
#      computer gunboat in the creek south of base 6 ordered once to attack a held, indestructible tank inland of it,
#      in its reach only from the sea west of the island: it sails round and fires at it, never staying 10 s out of
#      reach; a computer soldier on the shore of base 1 ordered to walk to base 6 across the bay (the long way round,
#      by the middle) leaves the shore and never stands still 10 s far from his goal. Before: the gunboat sailed to
#      the creek's end (2005,2815) and stayed there for good (its attack path search had no room for the way round,
#      and the fallback went to the water nearest the tank); the soldier stood on the shore (a ground unit's
#      hierarchical path always failed, its cell by cell search ran out of cells, findClosestPath took the shore).
#    - BayOfPigsUnmannedShip (a test copy, check_map.py scripts unmanned-ship; the owner's playtest of 30/12/2026, his
#      save 00000053.sav): an unmanned gunboat (as after Jarmen Kell's shot: the neutral player's) off the shore where he
#      saw it; one rebel ordered into it, a team of two to capture the nearest unowned unit (the script action of the
#      computer's team "Alert Capture Neutrals"): none runs on the spot 5 s; a rebel still takes over a Humvee made
#      unmanned on land. Before: the three walked to the shore nearest the gunboat (1760,2680) and ran on the spot there
#      for good (an infantryman may take over any unmanned vehicle, ActionManager::canEnterObject, also one afloat).
#    - BayOfPigsLandClick (a test copy, check_map.py scripts land-click; the boat audit after the owner's playtest of
#      30/12/2026): the local player's battleship and gunboat on the sea off base 2, selected and ordered to a point on
#      land inland of the bay between bases 1 and 2 (-testMapSelect, -testMapMove: his right click): each stops on the
#      water off the shore, its centre 15 or more from dry ground. Before: the battleship stopped at the bay's end with
#      its centre on the beach (4185,4505; the pathfinder's closest cell to the point was a cell of the coast).
#    - BayOfPigsFleetWaves (a test copy, check_map.py scripts fleet-waves; the owner's playtest of 30/12/2026: the
#      computer's battleship hunted once, when built, and then stood at its shipyard for 10 minutes): a Normal America
#      computer at start 4 owns that base's shipyard from the start (and $20000); the local player's Command Center and
#      dozer go at 1 s, an indestructible Power Plant of his on a plateau top (out of every ship's reach) keeps him in
#      the game; unarmed transports of his come on the open sea at 5 s, 450 s and 660 s, each far from the last and out
#      of sight of the computer's idle ships, FLEET_FRAMES frames: the computer's ships sink each of them (a ship of it
#      within 700 when the transport is gone). Its ship teams hunt again on every attack wave of the stock skirmish
#      scripts (../shipyard/ai_additions.py, the flag _LAUNCH_ATTACK its tanks attack on). Before: only the first was
#      sunk (by the gunboats' hunt when built), the other two stayed afloat to the end.
#    - BayOfPigsSix (five computer players and the idle local player, AI_FRAMES frames; the local player may be beaten by
#      then): the game runs without a crash,
#      the computers capture shipyards and build ships (../shipyard/ai_additions.py, as on Hormuz).
#    - BayOfPigsFerry (the owner's playtest of 15/12/2026: the computer's transport unloaded in his base and stayed there
#      for the rest of the game): an Easy China Tank General computer at start 4 against the idle local player at start
#      1 (a Hard one takes his base on foot before its second wave), FERRY_FRAMES frames, the transports and shipyards
#      tracked every 5 s; ../shipyard/check_ferry.py: its invasion lands in the local player's base, after each landing
#      the transport goes home to a shipyard (or is sunk on the way), no empty transport of it stays in his base, and one
#      transport brings two waves. Before (fork/master at aa884f303): at frame 13500 its transport was still at
#      (2505,4149) in his base, empty, in its invasion team, since about frame 9750.
#    The logic CRC of each run is written to logs/bay-of-pigs-map/crc.txt.
# Logs: logs/bay-of-pigs-map/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# STRINGS_BIGS (more .big files with a generals.csf, space separated), PLAY_TIMEOUT seconds per run (default 900),
# KEEP_MAPS=<folder> to keep the made map there, AI_FRAMES (default 18000: 10 minutes), SAIL_FRAMES (default 13500),
# FERRY_FRAMES (default 18000: 10 minutes; the idle local player is beaten at about 19400), FLEET_FRAMES (default 27000:
# 15 minutes).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-900}"
HERE="${PROJECT_ROOT}/scripts/qa/maps/bay_of_pigs"
LOG_DIR="${PROJECT_ROOT}/logs/bay-of-pigs-map"
AI_FRAMES="${AI_FRAMES:-18000}"
SAIL_FRAMES="${SAIL_FRAMES:-13500}"
FERRY_FRAMES="${FERRY_FRAMES:-18000}"
FLEET_FRAMES="${FLEET_FRAMES:-27000}"
NAME="Bay of Pigs"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
MAP="${USER_MAPS}/${NAME}/${NAME}.endmap"
mkdir -p "${USER_MAPS}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log "${LOG_DIR}/crc.txt"

fail=0
pass() { echo "PASS  $1"; }
failed() { echo "FAIL  $1"; fail=$((fail + 1)); }
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then pass "$1"; else failed "$1"; fi
}
# The PASS / FAIL lines of check_map.py for a run's log.
checks() {  # kind, run
    local output
    output="$(python3 -I "${HERE}/check_map.py" "$1" "${LOG_DIR}/$2.log" 2>&1)"
    echo "${output}" | sed -E "s/^(PASS|FAIL)  /\1  $2: /" | cut -c1-600
    fail=$((fail + $(echo "${output}" | grep -c '^FAIL') ))
    echo "${output}" | grep -q -E '^(PASS|FAIL|INFO)' || failed "$2: check_map.py $1 printed no check"
}

# The PASS / FAIL lines of ../shipyard/check_ferry.py for a run (the computer player1's transport after it landed).
ferry() {  # run, extra arguments...
    local output run="$1"
    shift
    output="$(python3 -I "${PROJECT_ROOT}/scripts/qa/maps/shipyard/check_ferry.py" "${LOG_DIR}/${run}.log" player1 \
        AmericaCommandCenter "$@" 2>&1)"
    echo "${output}" | sed -E "s/^(PASS|FAIL|INFO)  /\1  ${run}: /" | cut -c1-600
    fail=$((fail + $(echo "${output}" | grep -c '^FAIL')))
    echo "${output}" | grep -q -E '^(PASS|FAIL)' || failed "${run}: check_ferry.py printed no check"
}

# The map and every test copy of the runs below (check_map.py's scripts of each kind) in one editor session
# (build_bay_of_pigs_map.py --copy: the copies are the files a session of their own makes, one map build instead of
# eight), each copy into a Maps folder of its own (test_copy below puts it under its run's name).
COPIES=()
for kind in sail sail-direct capture ally-capture coast-sail ship-hunt shore-attack unmanned-ship land-click fleet-waves; do
    python3 -I "${HERE}/check_map.py" scripts "${kind}" "${PROFILE}/${kind}-test.json"
    COPIES+=(--copy "${PROFILE}/${kind}-maps" "${PROFILE}/${kind}-test.json")
done
"${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-1800}" python3 -I "${HERE}/build_bay_of_pigs_map.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${USER_MAPS}" "${COPIES[@]}" \
    > "${LOG_DIR}/build.log" 2>&1
# The map itself saved (a copy that fails fails its own run below).
built="$(grep -q -x -F "saved ${MAP}" "${LOG_DIR}/build.log"; echo $?)"
check "the map made with the editor's agent commands" "$([[ "${built}" == 0 && -f "${MAP}" ]]; echo $?)"
[[ "${built}" == 0 && -f "${MAP}" ]] || { tail -20 "${LOG_DIR}/build.log"; exit "${fail}"; }
"${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${EDITOR_TIMEOUT:-900}" python3 -I "${PROJECT_ROOT}/scripts/qa/maps/hormuz/check_base_areas.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${MAP}" \
    > "${LOG_DIR}/base-areas.log" 2>&1
check "every start's base area is buildable: nothing in it blocks a building, the ground flat enough (check_base_areas.py)" \
    "$(grep -q '^-- 0 failed$' "${LOG_DIR}/base-areas.log"; echo $?)"
grep -E "^(objects|FAIL)" "${LOG_DIR}/base-areas.log" | sed 's/^/  /'
check "the map's strings have no literal \\n (the shipyard's tooltips)" "$(python3 -I -c '
import sqlite3, sys
rows = sqlite3.connect("file:" + sys.argv[1] + "?mode=ro", uri=True).execute("select label, text from map_strings").fetchall()
bad = [label for label, text in rows if "\\n" in text]
sys.exit(1 if bad or not rows else 0)' "${MAP}" 2>> "${LOG_DIR}/build.log"; echo $?)"
check "every MAP: label of the map's INI is one of the map's strings" "$(python3 -I -c '
import re, sqlite3, sys
database = sqlite3.connect("file:" + sys.argv[1] + "?mode=ro", uri=True)
strings = {label.lower() for (label,) in database.execute("select label from map_strings")}
labels = set()
for (text,) in database.execute("select text from map_ini"):
    for line in bytes(text).decode("latin-1").splitlines():
        labels.update(re.findall(r"=\s*(MAP:\S+)", line.split(";")[0], re.IGNORECASE))
missing = sorted(label for label in labels if label.lower() not in strings)
print("labels:", len(labels), "not in map_strings:", missing, file=sys.stderr)
sys.exit(1 if missing or not labels else 0)' "${MAP}" 2>> "${LOG_DIR}/build.log"; echo $?)"
check "every countdown a player can get (PublicTimer = Yes) has its label GUI:<power> in every language" \
    "$(python3 -I "${PROJECT_ROOT}/scripts/qa/maps/check_countdown_labels.py" "${ZH_DATA}" "${MAP}" ${STRINGS_BIGS:-} \
        > "${LOG_DIR}/countdown-labels.log" 2>&1; echo $?)"

play() {  # name, frames, ai count, extra arguments...
    local name="$1" frames="$2" ai="$3"
    shift 3
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${PLAY_MAP:-${MAP}}" \
          -testMapFrames "${frames}" -testMapSeed 1 -testMapStart 1 -testMapAI "${ai}" "$@" ) > "${LOG_DIR}/${name}.log" 2>&1
    echo "exit $?" >> "${LOG_DIR}/${name}.log"
    grep -a -E "^TEST_MAP (ok|error|start|logic_crc)" "${LOG_DIR}/${name}.log" | sed "s/^/  ${name}: /" | cut -c1-300
    echo "${name} $(grep -a -o -E '^TEST_MAP logic_crc frame=[0-9]+ crc=[0-9A-F]+' "${LOG_DIR}/${name}.log" | sed 's/^TEST_MAP logic_crc //')" >> "${LOG_DIR}/crc.txt"
    if [[ -n "${LOCAL_MAY_LOSE:-}" ]]; then
        # The idle local player may be beaten by then (TEST_MAP error ... local_objects=0): the game still ran its frames.
        check "${name}: the map ran ${frames} frames as a skirmish (the idle local player may have lost)" \
            "$(grep -a -q -E "^TEST_MAP (ok frames=${frames} mode=skirmish|error frames=${frames} mode=skirmish .* local_objects=0 )" "${LOG_DIR}/${name}.log"; echo $?)"
    else
        check "${name}: the map ran ${frames} frames as a skirmish" \
            "$(grep -a -q -E "^TEST_MAP ok frames=${frames} mode=skirmish" "${LOG_DIR}/${name}.log"; echo $?)"
    fi
}

# A test copy of the map with check_map.py's scripts of that kind (made with the map at the start), under a name of
# its own in the user Maps folder.
test_copy() {  # kind, map name
    mkdir -p "${USER_MAPS}/$2"
    cp "${PROFILE}/$1-maps/${NAME}/${NAME}.endmap" "${USER_MAPS}/$2/$2.endmap"
}

python3 -I "${HERE}/check_map.py" points "${PROFILE}/points.txt"
python3 -I "${HERE}/check_map.py" coast-points "${PROFILE}/coast.txt"
play BayOfPigsLoad 900 5 -testMapFaction FactionAmerica \
    -testMapListObjects "$(python3 -I "${HERE}/check_map.py" load-objects)" \
    -testMapCells "$(cat "${PROFILE}/points.txt")"
checks load BayOfPigsLoad
play BayOfPigsCoast 30 1 -testMapFaction FactionAmerica -testMapCells "$(cat "${PROFILE}/coast.txt")"
checks coast BayOfPigsCoast

test_copy sail BayOfPigsSail
# The computer player Easy: the idle local player stays in the game until the ships are there.
PLAY_MAP="${USER_MAPS}/BayOfPigsSail/BayOfPigsSail.endmap" play BayOfPigsSail "${SAIL_FRAMES}" 1 \
    -testMapFaction FactionAmerica -testMapAIDifficulty easy -testMapListObjects EndShipBattleship
checks sail BayOfPigsSail

# The same ships, each ordered once straight to its route's end across the island.
test_copy sail-direct BayOfPigsSailDirect
PLAY_MAP="${USER_MAPS}/BayOfPigsSailDirect/BayOfPigsSailDirect.endmap" play BayOfPigsSailDirect 7200 1 \
    -testMapFaction FactionAmerica -testMapAIDifficulty easy -testMapListObjects EndShipBattleship
checks sail-direct BayOfPigsSailDirect

test_copy capture BayOfPigsCapture
PLAY_MAP="${USER_MAPS}/BayOfPigsCapture/BayOfPigsCapture.endmap" play BayOfPigsCapture 1800 1 \
    -testMapFaction FactionChina -testMapListObjects "EndTechShipyard;ChinaInfantryBlackLotus"
checks capture BayOfPigsCapture

# The owner's playtest of 15/12/2026: his computer ally's infantry began to capture his shipyard (the EVA's "our building
# is being captured") and stopped half a second later. The ally's capture hunt had chosen it while it was neutral. A second,
# Easy computer at start 6 is the enemy of both (with only allies left the game ends at once).
test_copy ally-capture BayOfPigsAllyCapture
PLAY_MAP="${USER_MAPS}/BayOfPigsAllyCapture/BayOfPigsAllyCapture.endmap" play BayOfPigsAllyCapture 4500 2 \
    -testMapFaction FactionChina -testMapAIStart "3;6" -testMapAIFaction "FactionAmerica;FactionGLA" \
    -testMapAIDifficulty easy -testMapTrackObjects 1 \
    -testMapListObjects "EndTechShipyard;ChinaInfantryRedguard"
checks ally-capture BayOfPigsAllyCapture

# The owner's playtest of 15/12/2026: ships sailed along the coasts on the beach.
test_copy coast-sail BayOfPigsCoastSail
PLAY_MAP="${USER_MAPS}/BayOfPigsCoastSail/BayOfPigsCoastSail.endmap" play BayOfPigsCoastSail 2700 1 \
    -testMapFaction FactionAmerica -testMapAIDifficulty easy -testMapTrackObjects 5 -testMapListObjects EndShipGunboat
checks coast-sail BayOfPigsCoastSail

# The same playtest: the computer's gunboats sailed deep into the bays between the lobes after targets inland.
test_copy ship-hunt BayOfPigsShipHunt
PLAY_MAP="${USER_MAPS}/BayOfPigsShipHunt/BayOfPigsShipHunt.endmap" play BayOfPigsShipHunt 2700 1 \
    -testMapStart 4 -testMapFaction FactionAmerica -testMapAIStart 6 -testMapAIDifficulty easy \
    -testMapTrackObjects 15 -testMapListObjects EndShipGunboat
checks ship-hunt BayOfPigsShipHunt

# The owner's playtest of 17/12/2026: a ship attacking a target inland stayed at the end of a creek out of range, and
# infantry ordered across a bay stood on the shore.
test_copy shore-attack BayOfPigsShoreAttack
PLAY_MAP="${USER_MAPS}/BayOfPigsShoreAttack/BayOfPigsShoreAttack.endmap" play BayOfPigsShoreAttack 3600 1 \
    -testMapStart 6 -testMapFaction FactionAmerica -testMapAIStart 3 -testMapAIDifficulty easy \
    -testMapTrackObjects 30 -testMapListObjects "EndShipGunboat;AmericaInfantryMissileDefender"
checks shore-attack BayOfPigsShoreAttack

# The owner's playtest of 30/12/2026 (his save 00000053.sav): the computer's Toxin Rebel ran on the spot on the shore next
# to a gunboat whose crew Jarmen Kell had shot.
test_copy unmanned-ship BayOfPigsUnmannedShip
PLAY_MAP="${USER_MAPS}/BayOfPigsUnmannedShip/BayOfPigsUnmannedShip.endmap" play BayOfPigsUnmannedShip 1800 1 \
    -testMapFaction FactionAmerica -testMapAIDifficulty easy -testMapTrackObjects 15 \
    -testMapListObjects "EndShipGunboat;GLAInfantryRebel;AmericaVehicleHumvee"
checks unmanned-ship BayOfPigsUnmannedShip

# The boat audit after that playtest: ships ordered to a point on land (a right click on the shore).
test_copy land-click BayOfPigsLandClick
PLAY_MAP="${USER_MAPS}/BayOfPigsLandClick/BayOfPigsLandClick.endmap" play BayOfPigsLandClick 2700 1 \
    -testMapFaction FactionAmerica -testMapAIStart 4 -testMapAIDifficulty easy -testMapTrackObjects 15 \
    -testMapListObjects "EndShipGunboat;EndShipBattleship" \
    -testMapSelect "LandClickBattleship+LandClickGunboat,45" -testMapMove "4600,4600,46"
checks land-click BayOfPigsLandClick

# The owner's playtest of 30/12/2026: the computer's battleship hunted once and then stood at its shipyard.
test_copy fleet-waves BayOfPigsFleetWaves
PLAY_MAP="${USER_MAPS}/BayOfPigsFleetWaves/BayOfPigsFleetWaves.endmap" play BayOfPigsFleetWaves \
    "${FLEET_FRAMES}" 1 -testMapFaction FactionAmerica -testMapAIStart 4 -testMapAIFaction FactionAmerica \
    -testMapAIDifficulty normal -testMapTrackObjects 30 \
    -testMapListObjects "EndShipGunboat;EndShipBattleship;EndShipTransport;AmericaPowerPlant"
checks fleet-waves BayOfPigsFleetWaves

LOCAL_MAY_LOSE=1 play BayOfPigsSix "${AI_FRAMES}" 5 -testMapFaction FactionAmerica \
    -testMapListObjects "EndTechShipyard;EndShipTransport;EndShipGunboat;EndShipTank;EndShipBattleship"
checks six BayOfPigsSix

LOCAL_MAY_LOSE=1 play BayOfPigsFerry "${FERRY_FRAMES}" 1 -testMapFaction FactionAmerica -testMapAIStart 4 \
    -testMapAIFaction FactionChinaTankGeneral -testMapAIDifficulty easy -testMapTrackObjects 150 \
    -testMapListObjects "EndTechShipyard;EndShipTransport;AmericaCommandCenter"
ferry BayOfPigsFerry --waves 2

# Every countdown shown in any run is of a power with a public timer, and its label is found (not MISSING).
bad_timers="$(grep -a -h "^TEST_MAP superweapon_timer " "${LOG_DIR}"/*.log | grep -v -E " public_timer=yes .* found=yes$")"
[[ -n "${bad_timers}" ]] && echo "${bad_timers}" | sed 's/^/  /'
check "every countdown shown in the runs has a public timer and its label found" "$([[ -z "${bad_timers}" ]]; echo $?)"

if [[ -n "${KEEP_MAPS:-}" ]]; then
    mkdir -p "${KEEP_MAPS}"
    cp "${MAP}" "${KEEP_MAPS}/"
    echo "  map kept in ${KEEP_MAPS}"
fi
echo "  logic CRCs:"; sed 's/^/    /' "${LOG_DIR}/crc.txt"
echo "-- ${fail} failed"
exit "${fail}"
