#!/usr/bin/env bash
# Headless test of the END triggers in the game (macOS), END-TRIGGERS-DESIGN.md 15 phase 4.
#
# Usage:
#   ./scripts/qa/maps/run-end-trigger-tests-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# Builds END map files at run time in a throwaway profile's user Maps folder from a stock map of the
# game's MapsZH.big (Tournament Desert; nothing from the game is written into the repository): the EA
# scripts of end-triggers/setup.json (add_map_scripts.py: player0 gets an oil derrick, a black market,
# a ranger that an EA script kills at 20 s and a barracks it kills at 35 s, all at Player_1_Start) and
# a trigger set, turned into an .endmap by `end-editor-cli --end-map`. The trigger sets are test data
# (arbitrary values, not game design):
#   - EndTriggerTest (end-triggers/triggers.etg): map.init, time.every(5) raising Level to 3 and
#     writing DepositAmount[TechOilDerrick] = 100 + 20 * Level, an initial DepositAmount of the black
#     market (30), a DepositAmount written once at map.init (Chem_GLABlackMarket 45), object.did_die
#     counting non-structures, object.did_die counting the deaths inside the map's area
#     InnerPerimeter1 (which holds Player_1_Start), the structure deaths there (object.is_structure) and
#     the deaths inside CombatZone, and a trigger that overflows every 10 s. The area checks only work
#     because an object.did_die trigger runs inside Object::onDie, while the dead object is still
#     whole. The object events in the engine's terms (END-TRIGGERS-DESIGN.md 9.10): a KindOf condition
#     leaving only the barracks of all the deaths, the death type (NORMAL: every death here), the kill
#     scored and the killer (none: the script's kills and the debris have no killer), ObjectStatus
#     DESTROYED (never at object.did_die or object.will_destroy, always at object.did_destroy), every
#     object.will_destroy and object.did_destroy, and the barracks' order: did_die, will_destroy,
#     did_destroy (StructureOrder 23123: first the AI's command center, which the skirmish AI takes
#     away at frame 0, AISkirmishPlayer, without a death). A -headless game prints each object event
#     (TEST_MAP object_event): 14 deaths (the ranger at 600, the barracks at 1050 and 12 of its
#     GenericDebris objects about 1.5 s later), 42 objects destroyed (the AI's command center, the
#     ranger at 840 after its slow death, the barracks at 1050 at once, and 39 GenericDebris: 27 in
#     their first frame without a death, the 12 dead ones about 2 s after their death), each
#     object.did_destroy right after its object.will_destroy.
#     Run with -testMapFrames 2430 -testMapSeed 1 (81 s): Ticks = 16 (frames 150 .. 2400), Level = 3,
#     Deaths = 13 (the ranger at frame 600, and the 12 GenericDebris the barracks throws when it dies
#     at frame 1050, which die about 1.5 s later), DeathsInArea = 14 (all of them, the barracks
#     too), StructureDeathsInArea = 1 (the barracks), DeathsElsewhere = 0, Big unchanged, "Overflows"
#     marked failed at frame 300 with one
#     TRIGGER_ERROR line (the line the editor reads from play.log) and the game going on; the
#     deposit table TechOilDerrick 160 (INI 200), GLABlackMarket 30 and Chem_GLABlackMarket 45 (INI 20);
#     player0 earned
#     140 + 5 * 160 (the derrick pays every 12 s, 140 at 12 s while Level is 2) + 40 * 30 = 2140.
#   - the same map with -testMapSaveFrame 900: saved and loaded at 30 s (between the two kills: the
#     barracks and its debris die after the load and are counted the same); at the end the same
#     variables, trigger states (the failed mark of frame 300 included), messages and deposit table as
#     without it, and the same object events (no event while the save loads; after the load the debris
#     die in other frames, as the game itself plays on differently after a load, see below). (The logic CRC itself is not compared: a save and load changes it on every map, EA
#     maps without END triggers too; checked on the stock Tournament Desert, 02/12/2026.)
#   - EndTriggerObjectTest (end-triggers/object-variables.etg, trigger text format 2): Tournament Desert with a
#     Ranger of player0 placed near Player_1_Start with the name Creature (end-triggers/object-variables.json). An
#     object variable starts as no_object(); map.init sets it with object_named("Creature") (looked up when it runs:
#     the map's objects do not exist yet when the set links), finds an object (CreatureFound = 1) of KindOf
#     INFANTRY (CreatureIsInfantry = 1), and every 5 s the variable is still the object of that name: 330 frames,
#     StillTheSame = 2 (frames 150 and 300). The same with -testMapSaveFrame 160: saved and loaded after the first
#     check, the same trigger lines (the object variable is saved by its type's name, design 9.13).
#   - EndTriggerPositionTest (end-triggers/positions.etg, format 2): the same Ranger named Creature at (800, 700)
#     and a waypoint Home at (1100.75, 1100.25) (end-triggers/positions.json). A position variable starts at
#     waypoint("Home") (linked at the load: the waypoints exist before the triggers load), cut to whole world units
#     (1100, 1100); map.init keeps object.position(Creature) (800, 700), so DistanceHome = 500 (the exact integer
#     square root of 300 * 300 + 400 * 400), the distance from no_position() (the position of no object) is -1,
#     Seen is not Home (SeenIsHome = 0), and every 5 s the creature still stands there at the same distance:
#     330 frames, StillThere = 2. The cells: Home 72090700 (1100 * 65536 + 1100), Seen 52429500 (800 * 65536 + 700).
#     The same with -testMapSaveFrame 160: the same trigger lines (position variables are saved as their cells by
#     the type's name).
#   - EndTriggerCreateTest (end-triggers/object-create.etg, format 2): map.init creates two Rangers (one as an action
#     line), Colonel Burton and a power plant for player(1) at the waypoints Spawn (900, 700) and Plant (1100, 1100)
#     (end-triggers/object-create.json): each belongs to player(1), the Ranger stands exactly at Spawn, the units
#     created after it at the free spots beside it (Burton at least a Ranger's radius from it), and no
#     position or a slot without a player (player(8)) makes nothing (no object). Every 5 s they are still there:
#     330 frames, StillThere = 2. EndTriggerCreateControl is the same map without triggers: the test's score counts
#     3 units and 1 building more and the same money spent (object.create is free). The same with
#     -testMapSaveFrame 160: the logic CRC is the same after the load, and so are the trigger and score lines.
#   - EndTriggerOrdersTest (end-triggers/orders.etg, format 2; END-SANDWORM-PLAN.md 6.3): on the map
#     (end-triggers/orders.json) a Humvee Transport of player0 and a Ranger Passenger that an EA script sends into it
#     at the start (NAMED_ENTER_NAMED). map.init creates an enemy Humvee for player(2) (the computer) and for player(1)
#     a Crusader, a Humvee and four Rangers; it orders the Crusader to attack the enemy Humvee (out of its sight: only
#     the order brings it there), a Ranger to attack the player's own Humvee (an ally: not a forced attack, nothing
#     happens), one Ranger to move to MoverGoal, another to StopperGoal, and gives orders that do nothing (no object, no
#     position, the object itself as its target) to the last. At 2 s the second mover is ordered to stop; at 5 s the
#     Passenger, inside the Transport, is ordered to attack and to move: nothing happens. Each hit on the enemy Humvee
#     orders the attack again (an order given inside the Crusader's weapon, which waits for the end of the frame), its
#     death sends the Crusader to AttackerGoal and gives the dying Humvee orders it does not take. At 18 s (frame 540
#     of 600): the enemy Humvee died, the first mover and the Crusader stand at their goals, the stopped Ranger has not
#     moved since 4 s, the Ranger with orders that do nothing and the one told to attack its ally stand where they were
#     made, the ally was never hit, the Passenger is still inside, and orders to the dead Humvee did nothing. The same
#     with -testMapSaveFrame 160 (the attack and the moves under way): the same logic CRC after the load, the same
#     trigger lines and the same objects (-testMapListObjects).
#   - EndTriggerTypeError (end-triggers/type-error.etg): a type error ends the game at the load,
#     with the message.
#   - EndTriggerBrokenRow (an empty set plus end-triggers/broken-row.txt as a raw row): a trigger row
#     that does not parse ends the game at the load, with the message.
#   - HormuzTest and HormuzProbe (END-TRIGGERS-DESIGN.md 13, phases 5, 13.2 and 13.3): the Hormuz set
#     (hormuz/hormuz.etg, the owner's starting numbers) on Tournament B, a stock map with sea and
#     islands, with the areas of the playtests added (hormuz/setup.json,
#     scripts/qa/maps/make_test_maps.py): Center (the middle square clear of the four bases'
#     InnerPerimeter areas, 1175..2325), Oil NW and Oil SE (the derricks' islands), Supplies SW and
#     Supplies NE (the corners with the extra supply docks); the replay macos_1p_hormuz_end_triggers.rep
#     plays on the same HormuzTest. EA scripts give player0 an oil derrick, kill at 12 s a ranger and a
#     humvee in Center and a ranger each in Oil NW, Supplies SW and Supplies NE (+10 each) and one on the
#     main island's shore (outside every area: nothing), at 22 s a barracks and a power plant in Center
#     (+50 each; their debris and the humvee's dead hull die later and add nothing), a power plant on the
#     shore (nothing), a GLA barracks of player0 in Center (+50), a civilian shop of the map's civilian
#     player in Center (nothing: no playable side) and a ToxicInfantry and a FlamingInfantry made in
#     Center (nothing: INFANTRY without SCORE), at 27 s the GLA barracks' hole (nothing: REBUILD_HOLE), at
#     32 s a power plant in Oil SE and sixteen in Oil NW (+850, capped at 1000). The level rises at the
#     death that takes the points to the next hundred, with a radar event at its object
#     (radar.create_event, INFORMATION): the plant in Center at 660 (95 to 145: level 1), the plant in Oil
#     SE and every second plant in Oil NW at 960 (190 to 1000: levels 2 to 10). It falls only when the
#     points are a whole level below its threshold, which takes longer than these runs. Worked out from
#     the rules (-5 every 10 s, every 5 s DepositAmount = 100 + 20 * TensionLevel, $100 from the load:
#     the set's initial value; the derrick pays every 12 s from 360):
#       frames  TensionPoints                              level  DepositAmount  player0 earned  radar events
#       60      0                                          0      100 (initial)  0               0
#       390     50 (0, +50 at 360)                         0      100            100 (360)       0
#       690     195 (45 at 600, +150 at 660)               1      100            100             1
#       1650    990 (190 at 900, +810 at 960, -5 at 1200, 1500)  10  300 (from 1050) 800 (100, 100, 300, 300)  10
#       3330    960 (eight decays since 960)               10     300            2300 (2 * 100 + 7 * 300)  10
#     "Crisis in the strait" once, at 1050 (the first price at level 8 or more); the income display
#     shows "Oil" and the price; money = 10000 + earned. HormuzProbe adds probe triggers
#     (hormuz/probe.etg) and shows that objects which are neither units nor structures (debris, hulls)
#     did die inside the areas, and a unit outside them, the two bodies, the hole and the shop inside
#     them, while TensionPoints is the same: the conditions left them out.
# Logs: logs/end-triggers/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds per run (default 300).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
FRAMES=2430
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/end-triggers"
LOG_DIR="${PROJECT_ROOT}/logs/end-triggers"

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
mkdir -p "${PROFILE}/source"
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${PROFILE}/source/source.map" "${TEST_DIR}/setup.json" || exit 100
mkdir -p "${PROFILE}/source-objects"
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${PROFILE}/source-objects/source-objects.map" "${TEST_DIR}/object-variables.json" \
    || exit 100
mkdir -p "${PROFILE}/source-positions"
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${PROFILE}/source-positions/source-positions.map" "${TEST_DIR}/positions.json" \
    || exit 100
mkdir -p "${PROFILE}/source-orders"
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${PROFILE}/source-orders/source-orders.map" "${TEST_DIR}/orders.json" \
    || exit 100
mkdir -p "${PROFILE}/source-create"
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${PROFILE}/source-create/source-create.map" "${TEST_DIR}/object-create.json" \
    || exit 100
printf 'etg 1\n' > "${PROFILE}/empty.etg"

make_map() {  # name, trigger set, [raw row]
    mkdir -p "${USER_MAPS}/$1"
    "${CLI}" --end-map "${PROFILE}/source/source.map" "$2" "${USER_MAPS}/$1/$1.endmap" ${3:+"$3"} || exit 100
}
make_map EndTriggerTest "${TEST_DIR}/triggers.etg"
mkdir -p "${USER_MAPS}/EndTriggerObjectTest"
"${CLI}" --end-map "${PROFILE}/source-objects/source-objects.map" "${TEST_DIR}/object-variables.etg" \
    "${USER_MAPS}/EndTriggerObjectTest/EndTriggerObjectTest.endmap" || exit 100
mkdir -p "${USER_MAPS}/EndTriggerPositionTest"
"${CLI}" --end-map "${PROFILE}/source-positions/source-positions.map" "${TEST_DIR}/positions.etg" \
    "${USER_MAPS}/EndTriggerPositionTest/EndTriggerPositionTest.endmap" || exit 100
for created in EndTriggerCreateTest:object-create.etg EndTriggerCreateControl:-; do
    created_map="${created%%:*}" created_set="${TEST_DIR}/${created#*:}"
    [[ "${created#*:}" == - ]] && created_set="${PROFILE}/empty.etg"
    mkdir -p "${USER_MAPS}/${created_map}"
    "${CLI}" --end-map "${PROFILE}/source-create/source-create.map" "${created_set}" \
        "${USER_MAPS}/${created_map}/${created_map}.endmap" || exit 100
done
mkdir -p "${USER_MAPS}/EndTriggerOrdersTest"
"${CLI}" --end-map "${PROFILE}/source-orders/source-orders.map" "${TEST_DIR}/orders.etg" \
    "${USER_MAPS}/EndTriggerOrdersTest/EndTriggerOrdersTest.endmap" || exit 100
make_map EndTriggerTypeError "${TEST_DIR}/type-error.etg"
make_map EndTriggerBrokenRow "${PROFILE}/empty.etg" "${TEST_DIR}/broken-row.txt"
python3 -I "${PROJECT_ROOT}/scripts/qa/maps/make_test_maps.py" "${ZH_DATA}" "${CLI}" "${USER_MAPS}" HormuzTest HormuzProbe > /dev/null \
    || { echo "could not build the Hormuz test maps" >&2; exit 100; }

play() {  # map name, log name, extra arguments...
    local map="$1" log="${LOG_DIR}/$2.log"
    shift 2
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -testMap "${USER_MAPS}/${map}/${map}.endmap" \
          -testMapFrames "${PLAY_FRAMES:-${FRAMES}}" -testMapSeed 1 "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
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
check_count() {  # description, log, extended regex, expected number of matching lines
    local count
    count=$(grep -a -E -c "$3" "$2")
    if [[ "${count}" == "$4" ]]; then
        echo "PASS  $1"
    else
        echo "FAIL  $1 (${count} lines matching $3, expected $4)"
        fail=$((fail + 1))
    fi
}

play EndTriggerTest EndTriggerTest
play EndTriggerTest EndTriggerSaveLoad -testMapSaveFrame 900
PLAY_FRAMES=330 play EndTriggerObjectTest EndTriggerObjectTest
PLAY_FRAMES=330 play EndTriggerObjectTest EndTriggerObjectSaveLoad -testMapSaveFrame 160
PLAY_FRAMES=330 play EndTriggerPositionTest EndTriggerPositionTest
PLAY_FRAMES=330 play EndTriggerPositionTest EndTriggerPositionSaveLoad -testMapSaveFrame 160
PLAY_FRAMES=330 play EndTriggerCreateTest EndTriggerCreateTest
PLAY_FRAMES=330 play EndTriggerCreateTest EndTriggerCreateSaveLoad -testMapSaveFrame 160
PLAY_FRAMES=330 play EndTriggerCreateControl EndTriggerCreateControl
ORDERED_OBJECTS='AmericaTankCrusader;AmericaVehicleHumvee;AmericaInfantryRanger'
PLAY_FRAMES=600 play EndTriggerOrdersTest EndTriggerOrdersTest -testMapListObjects "${ORDERED_OBJECTS}"
PLAY_FRAMES=600 play EndTriggerOrdersTest EndTriggerOrdersSaveLoad -testMapSaveFrame 160 -testMapListObjects "${ORDERED_OBJECTS}"
play EndTriggerTypeError EndTriggerTypeError
play EndTriggerBrokenRow EndTriggerBrokenRow
for frames in 60 390 690 1650 3330; do
    PLAY_FRAMES="${frames}" play HormuzTest "Hormuz${frames}"
done
PLAY_FRAMES=3330 play HormuzProbe HormuzProbe

log="${LOG_DIR}/EndTriggerTest.log"
grep -a -E "^(TEST_MAP|TRIGGER_ERROR)" "${log}" | grep -v -E 'deposit_amount type=(Slth|GC|Demo|Chem|Fake)' | sed "s/^/  EndTriggerTest: /"
check "the map ran" "${log}" "^TEST_MAP ok frames=${FRAMES} "
check "read as an END map file" "${log}" "^TEST_MAP end_map open=yes file=end_map "
check "the triggers are active, every function implemented" "${log}" \
    "^TEST_MAP end_triggers active=yes triggers=14 variables=19 .* missing_functions=-$"
check "the trigger library's KindOf, ObjectStatus and DeathType names are the game's" "${log}" \
    "^TEST_MAP end_triggers_engine_names kind_of=117 object_status=45 death_type=22 different=-$"
check "map.init ran, one message" "${log}" "^TEST_MAP trigger_message frame=0 text='END triggers run'$"
check "the crisis message at the third tick" "${log}" "^TEST_MAP trigger_message frame=450 text='Crisis'$"
check "Ticks = 16" "${log}" "^TEST_MAP trigger_variable name=Ticks value=16$"
check "Level = 3" "${log}" "^TEST_MAP trigger_variable name=Level value=3$"
check "Deaths = 13 (the ranger and the barracks' 12 debris)" "${log}" "^TEST_MAP trigger_variable name=Deaths value=13$"
check "DeathsInArea = 14 (they and the barracks died inside InnerPerimeter1)" "${log}" \
    "^TEST_MAP trigger_variable name=DeathsInArea value=14$"
check "StructureDeathsInArea = 1 (the barracks)" "${log}" "^TEST_MAP trigger_variable name=StructureDeathsInArea value=1$"
check "DeathsElsewhere = 0 (nothing died inside CombatZone)" "${log}" "^TEST_MAP trigger_variable name=DeathsElsewhere value=0$"
check "Big unchanged (every run aborted)" "${log}" "^TEST_MAP trigger_variable name=Big value=2147483000$"
check "Crisis = true" "${log}" "^TEST_MAP trigger_variable name=Crisis value=1$"
check "Overflows: failed at frame 300, still on" "${log}" \
    '^TEST_MAP trigger name="Overflows" on=1 failed=1 failed_frame=300 failure=Trigger "Overflows" failed: integer overflow in actions/0 \(Big \+ 1000: 2147483000 \+ 1000\)$'
check "the other triggers did not fail" "${log}" '^TEST_MAP trigger name="Every 5 seconds" on=1 failed=0 failed_frame=0 failure=-$'
check_count "one TRIGGER_ERROR line for eight failed runs" "${log}" "^TRIGGER_ERROR " 1
check "the TRIGGER_ERROR line" "${log}" \
    '^TRIGGER_ERROR frame=300 trigger="Overflows" path=actions/0 line=[0-9]+ column=[0-9]+ length=[0-9]+ kind=overflow message="Trigger \\"Overflows\\" failed: integer overflow in actions/0 \(Big \+ 1000: 2147483000 \+ 1000\)"$'
check "deposit table: TechOilDerrick 160" "${log}" "^TEST_MAP deposit_amount type=TechOilDerrick amount=160 ini=200$"
check "deposit table: GLABlackMarket 30 (the initial value)" "${log}" "^TEST_MAP deposit_amount type=GLABlackMarket amount=30 ini=20$"
check "deposit table: Chem_GLABlackMarket 45 (written at map.init)" "${log}" "^TEST_MAP deposit_amount type=Chem_GLABlackMarket amount=45 ini=20$"
check "player0 earned 2140" "${log}" "^TEST_MAP player index=[0-9]+ name='player0' money=[0-9]+ earned=2140$"

# The object events in the engine's terms (END-TRIGGERS-DESIGN.md 9.10).
check "StructureDeaths = 1 (the KindOf STRUCTURE condition leaves only the barracks)" "${log}" \
    "^TEST_MAP trigger_variable name=StructureDeaths value=1$"
check "NormalDeaths = 14 (every death here is DeathType NORMAL)" "${log}" "^TEST_MAP trigger_variable name=NormalDeaths value=14$"
check "ScoredKills = 0 (no killer: no kill is scored)" "${log}" "^TEST_MAP trigger_variable name=ScoredKills value=0$"
check "KillerKnown = 0 (event.killer() is no object)" "${log}" "^TEST_MAP trigger_variable name=KillerKnown value=0$"
check "DestroyedAtDeath = 0 (object.did_die: not DESTROYED yet)" "${log}" "^TEST_MAP trigger_variable name=DestroyedAtDeath value=0$"
check "WillDestroys = 42" "${log}" "^TEST_MAP trigger_variable name=WillDestroys value=42$"
check "DidDestroys = 42" "${log}" "^TEST_MAP trigger_variable name=DidDestroys value=42$"
check "DestroyedAtWill = 0 (object.will_destroy: not DESTROYED yet)" "${log}" "^TEST_MAP trigger_variable name=DestroyedAtWill value=0$"
check "DestroyedAtDid = 42 (object.did_destroy: always DESTROYED)" "${log}" "^TEST_MAP trigger_variable name=DestroyedAtDid value=42$"
check "StructureOrder = 23123 (the AI's command center destroyed; the barracks did die, will destroy, did destroy)" "${log}" \
    "^TEST_MAP trigger_variable name=StructureOrder value=23123$"
check "VehiclesDestroyed = 0" "${log}" "^TEST_MAP trigger_variable name=VehiclesDestroyed value=0$"
check "the barracks did die at 1050" "${log}" "^TEST_MAP object_event event=object.did_die frame=1050 id=[0-9]+ type=AmericaBarracks death_type=0 killer=0 kill_scored=0$"
check "the barracks did get destroyed at 1050" "${log}" "^TEST_MAP object_event event=object.did_destroy frame=1050 id=[0-9]+ type=AmericaBarracks "
check "the structure messages at 0 and 1050" "${log}" "^TEST_MAP trigger_message frame=1050 text='structure did destroy'$"
check_count "14 object.did_die events" "${log}" "^TEST_MAP object_event event=object.did_die " 14
check_count "12 of them GenericDebris (debris are objects too)" "${log}" "^TEST_MAP object_event event=object.did_die .* type=GenericDebris " 12
check_count "42 object.will_destroy events" "${log}" "^TEST_MAP object_event event=object.will_destroy " 42
check_count "42 object.did_destroy events" "${log}" "^TEST_MAP object_event event=object.did_destroy " 42
# Each object.did_destroy comes right after the object.will_destroy of the same object and frame, and an
# object that died was destroyed later, never before its death.
if awk '/^TEST_MAP object_event/ {
          split($3, e, "="); split($4, f, "="); split($5, i, "=");
          if (e[2] == "object.did_destroy" && (last != "object.will_destroy " i[2] " " f[2])) bad = 1;
          if (e[2] == "object.did_die") died[i[2]] = f[2];
          if (e[2] == "object.will_destroy" && (i[2] in died) && f[2] < died[i[2]]) bad = 1;
          last = e[2] " " i[2] " " f[2] }
        END { exit bad }' "${log}"; then
    echo "PASS  every object.did_destroy right after its object.will_destroy; destroyed after its death"
else
    echo "FAIL  the order of the object events"
    fail=$((fail + 1))
fi

saved="${LOG_DIR}/EndTriggerSaveLoad.log"
grep -a -E "^TEST_MAP (save_load|trigger|ok|error)" "${saved}" | sed "s/^/  EndTriggerSaveLoad: /"
check "save and load: the map ran" "${saved}" "^TEST_MAP ok frames=${FRAMES} "
check "save and load: saved and loaded at frame 900" "${saved}" "^TEST_MAP save_load frame=900 loaded_frame=900 "
check_count "save and load: map.init did not run again after the load" "${saved}" "^TEST_MAP trigger_message .* text='END triggers run'" 1
if diff <(grep -a -E '^TEST_MAP (trigger|deposit_amount)' "${log}") <(grep -a -E '^TEST_MAP (trigger|deposit_amount)' "${saved}") > /dev/null; then
    echo "PASS  save and load: the same variables, trigger states, failed marks, messages and deposit table as without"
else
    echo "FAIL  save and load: the trigger or deposit lines differ from the run without"
    diff <(grep -a -E '^TEST_MAP (trigger|deposit_amount)' "${log}") <(grep -a -E '^TEST_MAP (trigger|deposit_amount)' "${saved}") | sed 's/^/  /'
    fail=$((fail + 1))
fi
# The same object events (which event, which object): none while the save loads. Their frames after the
# load may differ (the debris fly differently after a load, as the logic CRC does, see above).
object_events() { grep -a -E '^TEST_MAP object_event ' "$1" | awk '{print $3, $5, $6}' | sort; }
if diff <(object_events "${log}") <(object_events "${saved}") > /dev/null; then
    echo "PASS  save and load: the same object events, none while the save loads"
else
    echo "FAIL  save and load: other object events than without"
    diff <(object_events "${log}") <(object_events "${saved}") | sed 's/^/  /'
    fail=$((fail + 1))
fi

# The Hormuz set (END-TRIGGERS-DESIGN.md 13) over time: the values the header works out.
objects="${LOG_DIR}/EndTriggerObjectTest.log"
grep -a -E "^(TEST_MAP (trigger|ok|end_triggers )|TRIGGER_ERROR)" "${objects}" | sed "s/^/  EndTriggerObjectTest: /"
check "objects: the map ran" "${objects}" "^TEST_MAP ok frames=330 "
check "objects: two triggers, four variables, every function implemented" "${objects}" \
    "^TEST_MAP end_triggers active=yes triggers=2 variables=4 .* missing_functions=-$"
check "objects: map.init found the placed object named Creature (an object ID, not no_object())" "${objects}" \
    "^TEST_MAP trigger_variable name=Creature value=[1-9][0-9]*$"
check "objects: CreatureFound = 1" "${objects}" "^TEST_MAP trigger_variable name=CreatureFound value=1$"
check "objects: CreatureIsInfantry = 1 (the Ranger)" "${objects}" "^TEST_MAP trigger_variable name=CreatureIsInfantry value=1$"
check "objects: StillTheSame = 2 (frames 150 and 300)" "${objects}" "^TEST_MAP trigger_variable name=StillTheSame value=2$"
check_count "objects: no trigger failed" "${objects}" "^(TRIGGER_ERROR|TEST_MAP trigger name=.* failed=1)" 0
objects_saved="${LOG_DIR}/EndTriggerObjectSaveLoad.log"
check "objects, save and load: saved and loaded at frame 160" "${objects_saved}" "^TEST_MAP save_load frame=160 loaded_frame=160 "
if diff <(grep -a -E '^TEST_MAP trigger' "${objects}") <(grep -a -E '^TEST_MAP trigger' "${objects_saved}") > /dev/null; then
    echo "PASS  objects, save and load: the same object variable and trigger lines as without"
else
    echo "FAIL  objects, save and load: the trigger lines differ from the run without"
    diff <(grep -a -E '^TEST_MAP trigger' "${objects}") <(grep -a -E '^TEST_MAP trigger' "${objects_saved}") | sed 's/^/  /'
    fail=$((fail + 1))
fi

positions="${LOG_DIR}/EndTriggerPositionTest.log"
grep -a -E "^(TEST_MAP (trigger|ok|end_triggers )|TRIGGER_ERROR)" "${positions}" | sed "s/^/  EndTriggerPositionTest: /"
check "positions: the map ran" "${positions}" "^TEST_MAP ok frames=330 "
check "positions: two triggers, seven variables, every function implemented" "${positions}" \
    "^TEST_MAP end_triggers active=yes triggers=2 variables=7 .* missing_functions=-$"
check "positions: Home is waypoint(\"Home\") cut to (1100, 1100)" "${positions}" \
    "^TEST_MAP trigger_variable name=Home value=72090700$"
check "positions: Seen is the creature's position (800, 700)" "${positions}" \
    "^TEST_MAP trigger_variable name=Seen value=52429500$"
check "positions: DistanceHome = 500" "${positions}" "^TEST_MAP trigger_variable name=DistanceHome value=500$"
check "positions: the distance from no_position() is -1" "${positions}" \
    "^TEST_MAP trigger_variable name=DistanceNowhere value=-1$"
check "positions: SeenIsHome = 0" "${positions}" "^TEST_MAP trigger_variable name=SeenIsHome value=0$"
check "positions: StillThere = 2 (frames 150 and 300)" "${positions}" "^TEST_MAP trigger_variable name=StillThere value=2$"
check_count "positions: no trigger failed" "${positions}" "^(TRIGGER_ERROR|TEST_MAP trigger name=.* failed=1)" 0
positions_saved="${LOG_DIR}/EndTriggerPositionSaveLoad.log"
check "positions, save and load: saved and loaded at frame 160" "${positions_saved}" "^TEST_MAP save_load frame=160 loaded_frame=160 "
if diff <(grep -a -E '^TEST_MAP trigger' "${positions}") <(grep -a -E '^TEST_MAP trigger' "${positions_saved}") > /dev/null; then
    echo "PASS  positions, save and load: the same position variable and trigger lines as without"
else
    echo "FAIL  positions, save and load: the trigger lines differ from the run without"
    diff <(grep -a -E '^TEST_MAP trigger' "${positions}") <(grep -a -E '^TEST_MAP trigger' "${positions_saved}") | sed 's/^/  /'
    fail=$((fail + 1))
fi

created="${LOG_DIR}/EndTriggerCreateTest.log"
grep -a -E "^(TEST_MAP (trigger|ok|end_triggers |score )|TRIGGER_ERROR)" "${created}" | sed "s/^/  EndTriggerCreateTest: /"
check "object.create: the map ran" "${created}" "^TEST_MAP ok frames=330 "
check "object.create: two triggers, twelve variables, every function implemented" "${created}" \
    "^TEST_MAP end_triggers active=yes triggers=2 variables=12 .* missing_functions=-$"
for owned in RangerIsMine BurtonIsMine PlantIsMine; do
    check "object.create: ${owned} = 1 (the created object belongs to player(1))" "${created}" \
        "^TEST_MAP trigger_variable name=${owned} value=1$"
done
check "object.create: the Ranger stands exactly at Spawn" "${created}" "^TEST_MAP trigger_variable name=RangerOnSpawn value=1$"
check "object.create: Burton, created at Spawn after the Rangers, stands beside them, not on them" "${created}" \
    "^TEST_MAP trigger_variable name=BurtonBesideRanger value=1$"
check "object.create: no position and no player make nothing" "${created}" "^TEST_MAP trigger_variable name=MadeNothing value=1$"
check "object.create: StillThere = 2 (frames 150 and 300)" "${created}" "^TEST_MAP trigger_variable name=StillThere value=2$"
check_count "object.create: no trigger failed" "${created}" "^(TRIGGER_ERROR|TEST_MAP trigger name=.* failed=1)" 0
score_of() {  # log: player0's score line, without its index
    local index
    index="$(grep -a -E -o "^TEST_MAP player index=[0-9]+ name='player0' " "$1" | head -1 | sed -E 's/.*index=([0-9]+) .*/\1/')"
    grep -a -E "^TEST_MAP score index=${index:-none} " "$1" | tail -1 | sed -E 's/^TEST_MAP score index=[0-9]+ //'
}
score_field() {  # score, field
    sed -E "s/.*$2=(-?[0-9]+).*/\1/" <<< "$1"
}
created_score="$(score_of "${created}")"
control_score="$(score_of "${LOG_DIR}/EndTriggerCreateControl.log")"
echo "  object.create: player0's score '${created_score}', without the triggers '${control_score}'"
if [[ -n "${created_score}" && -n "${control_score}" ]] &&
    (( $(score_field "${created_score}" units_built) == $(score_field "${control_score}" units_built) + 3 )) &&
    (( $(score_field "${created_score}" buildings_built) == $(score_field "${control_score}" buildings_built) + 1 )) &&
    (( $(score_field "${created_score}" money_spent) == $(score_field "${control_score}" money_spent) )); then
    echo "PASS  object.create: counted as built (3 units, 1 building more), no money spent"
else
    echo "FAIL  object.create: the score is not 3 units and 1 building more with the same money spent"
    fail=$((fail + 1))
fi
created_saved="${LOG_DIR}/EndTriggerCreateSaveLoad.log"
check "object.create, save and load: the same logic CRC after the load of frame 160" "${created_saved}" \
    "^TEST_MAP save_load frame=160 loaded_frame=160 crc_before=([0-9A-F]{8}) crc_after=\1 "
if diff <(grep -a -E '^TEST_MAP (trigger|score )' "${created}") <(grep -a -E '^TEST_MAP (trigger|score )' "${created_saved}") > /dev/null; then
    echo "PASS  object.create, save and load: the same trigger and score lines as without"
else
    echo "FAIL  object.create, save and load: the trigger or score lines differ from the run without"
    diff <(grep -a -E '^TEST_MAP (trigger|score )' "${created}") <(grep -a -E '^TEST_MAP (trigger|score )' "${created_saved}") | sed 's/^/  /'
    fail=$((fail + 1))
fi

ordered="${LOG_DIR}/EndTriggerOrdersTest.log"
grep -a -E "^(TEST_MAP (trigger|ok|end_triggers |list_object )|TRIGGER_ERROR)" "${ordered}" | sed "s/^/  EndTriggerOrdersTest: /"
check "orders: the map ran" "${ordered}" "^TEST_MAP ok frames=600 "
check "orders: five triggers, nineteen variables, every function implemented" "${ordered}" \
    "^TEST_MAP end_triggers active=yes triggers=5 variables=19 .* missing_functions=-$"
check "orders: object.attack, the Crusader destroyed the enemy Humvee" "${ordered}" "^TEST_MAP trigger_variable name=TargetDied value=1$"
check "orders: the enemy Humvee was hit (and each hit ordered the attack again)" "${ordered}" \
    "^TEST_MAP trigger_variable name=Hits value=[1-9][0-9]*$"
check "orders: object.move_to, the Ranger stands at MoverGoal" "${ordered}" "^TEST_MAP trigger_variable name=MoverAtGoal value=1$"
check "orders: object.stop, the stopped Ranger stayed where it stopped, far from its goal" "${ordered}" \
    "^TEST_MAP trigger_variable name=StopperStayed value=1$"
check "orders: an order of object.did_die, the Crusader stands at AttackerGoal" "${ordered}" \
    "^TEST_MAP trigger_variable name=AttackerAtGoal value=1$"
check "orders: no object, no position and the object itself as its target did nothing" "${ordered}" \
    "^TEST_MAP trigger_variable name=IdleStayed value=1$"
check_count "orders: the enemy Humvee is gone (orders to it after its death did nothing), the two of player0 are left" \
    "${ordered}" "^TEST_MAP list_object id=[0-9]+ template=AmericaVehicleHumvee .* player_name='player0' " 2
check_count "orders: no enemy Humvee is left" "${ordered}" \
    "^TEST_MAP list_object id=[0-9]+ template=AmericaVehicleHumvee .* player_name='player1' " 0
check "orders: object.attack of an ally does nothing (not forced): the ally was never hit" "${ordered}" \
    "^TEST_MAP trigger_variable name=FriendHits value=0$"
check "orders: object.attack of an ally does nothing: the Ranger stands where it was made" "${ordered}" \
    "^TEST_MAP trigger_variable name=PeacefulStayed value=1$"
check "orders: the Passenger inside the Transport was given orders at 5 s" "${ordered}" \
    "^TEST_MAP trigger_variable name=PassengerOrdered value=1$"
check_count "orders: orders to a contained Ranger do nothing, the Passenger is still inside" "${ordered}" \
    "^TEST_MAP list_object id=[0-9]+ template=AmericaInfantryRanger name='Passenger' .* contained=yes " 1
check_count "orders: no trigger failed" "${ordered}" "^(TRIGGER_ERROR|TEST_MAP trigger name=.* failed=1)" 0
ordered_saved="${LOG_DIR}/EndTriggerOrdersSaveLoad.log"
check "orders, save and load: the same logic CRC after the load of frame 160" "${ordered_saved}" \
    "^TEST_MAP save_load frame=160 loaded_frame=160 crc_before=([0-9A-F]{8}) crc_after=\1 "
ordered_lines() { grep -a -E '^TEST_MAP (trigger|list_object )' "$1"; }
if [[ -n "$(ordered_lines "${ordered}")" ]] && diff <(ordered_lines "${ordered}") <(ordered_lines "${ordered_saved}") > /dev/null; then
    echo "PASS  orders, save and load: the same trigger and object lines as without (the orders were saved in the AI)"
else
    echo "FAIL  orders, save and load: the trigger or object lines differ from the run without"
    diff <(ordered_lines "${ordered}") <(ordered_lines "${ordered_saved}") | sed 's/^/  /'
    fail=$((fail + 1))
fi

hormuz_check() {  # frames, TensionPoints, TensionLevel, DepositAmount, earned, radar events
    local log="${LOG_DIR}/Hormuz$1.log"
    grep -a -E "^(TEST_MAP (trigger|radar_event|deposit_amount type=TechOilDerrick|oil_income|player index=[0-9]+ name='player0'|ok|end_triggers )|TRIGGER_ERROR)" "${log}" \
        | sed "s/^/  Hormuz$1: /"
    check "Hormuz $1: the map ran" "${log}" "^TEST_MAP ok frames=$1 "
    check "Hormuz $1: seven triggers, every function implemented" "${log}" \
        "^TEST_MAP end_triggers active=yes triggers=7 variables=2 .* missing_functions=-$"
    check "Hormuz $1: TensionPoints = $2" "${log}" "^TEST_MAP trigger_variable name=TensionPoints value=$2$"
    check "Hormuz $1: TensionLevel = $3" "${log}" "^TEST_MAP trigger_variable name=TensionLevel value=$3$"
    check "Hormuz $1: DepositAmount[TechOilDerrick] = 100 + 20 * $3 = $4" "${log}" \
        "^TEST_MAP deposit_amount type=TechOilDerrick amount=$4 ini=200$"
    check "Hormuz $1: the income display shows Oil \$$4" "${log}" \
        "^TEST_MAP oil_income_display type='TechOilDerrick' text='Oil' income=$4$"
    check "Hormuz $1: player0 earned $5, money 10000 + $5" "${log}" \
        "^TEST_MAP player index=[0-9]+ name='player0' money=$((10000 + $5)) earned=$5$"
    check_count "Hormuz $1: no trigger failed" "${log}" "^(TRIGGER_ERROR|TEST_MAP trigger name=.* failed=1)" 0
    check_count "Hormuz $1: $6 radar events, all INFORMATION" "${log}" "^TEST_MAP radar_event frame=[0-9]+ type=INFORMATION " "$6"
    check_count "Hormuz $1: no other radar event" "${log}" "^TEST_MAP radar_event " "$6"
}
hormuz_check 60 0 0 100 0 0
check_count "Hormuz 60: no price written yet, the \$100 is the set's initial value" "${LOG_DIR}/Hormuz60.log" \
    "^TEST_MAP trigger_message " 0
hormuz_check 390 50 0 100 100 0
check "Hormuz 390: the ranger and the humvee in Center, the rangers in the areas and on the shore died at 360" \
    "${LOG_DIR}/Hormuz390.log" "^TEST_MAP object_event event=object.did_die frame=360 .* type=AmericaVehicleHumvee "
check_count "Hormuz 390: five rangers died" "${LOG_DIR}/Hormuz390.log" \
    "^TEST_MAP object_event event=object.did_die frame=360 .* type=AmericaInfantryRanger " 5
check_count "Hormuz 390: no crisis yet" "${LOG_DIR}/Hormuz390.log" "^TEST_MAP trigger_message " 0
hormuz_check 690 195 1 100 100 1
check "Hormuz 690: the barracks died at 660" "${LOG_DIR}/Hormuz690.log" \
    "^TEST_MAP object_event event=object.did_die frame=660 .* type=AmericaBarracks "
check "Hormuz 690: the radar event at the power plant in Center (95 to 145: level 1)" "${LOG_DIR}/Hormuz690.log" \
    "^TEST_MAP radar_event frame=660 type=INFORMATION x=2050 y=1950 "
check "Hormuz 690: the GLA barracks died at 660 (+50)" "${LOG_DIR}/Hormuz690.log" \
    "^TEST_MAP object_event event=object.did_die frame=660 .* type=GLABarracks "
check "Hormuz 690: the civilian shop died at 660 (nothing)" "${LOG_DIR}/Hormuz690.log" \
    "^TEST_MAP object_event event=object.did_die frame=660 .* type=MogadishuShop01 "
check "Hormuz 690: the ToxicInfantry died at 660 (nothing)" "${LOG_DIR}/Hormuz690.log" \
    "^TEST_MAP object_event event=object.did_die frame=660 .* type=ToxicInfantry "
check "Hormuz 690: the FlamingInfantry died at 660 (nothing)" "${LOG_DIR}/Hormuz690.log" \
    "^TEST_MAP object_event event=object.did_die frame=660 .* type=FlamingInfantry "
hormuz_check 1650 990 10 300 800 10
check "Hormuz 1650: the GLA barracks' hole died at 810 (nothing)" "${LOG_DIR}/Hormuz1650.log" \
    "^TEST_MAP object_event event=object.did_die frame=810 .* type=GLAHoleBarracks "
check_count "Hormuz 1650: nineteen power plants died (one in Center, one on the shore, one in Oil SE, sixteen in Oil NW)" "${LOG_DIR}/Hormuz1650.log" \
    "^TEST_MAP object_event event=object.did_die .* type=AmericaPowerPlant " 19
check_count "Hormuz 1650: a radar event at 960 at the power plant in Oil SE (190 to 240: level 2)" "${LOG_DIR}/Hormuz1650.log" \
    "^TEST_MAP radar_event frame=960 type=INFORMATION x=3000 y=700 " 1
check_count "Hormuz 1650: eight radar events at 960, at every second power plant in Oil NW (levels 3 to 10)" "${LOG_DIR}/Hormuz1650.log" \
    "^TEST_MAP radar_event frame=960 type=INFORMATION x=(420|660) y=(2850|2970|3090|3210) " 8
hormuz_check 3330 960 10 300 2300 10
for frames in 1650 3330; do
    check_count "Hormuz ${frames}: \"Crisis in the strait\" once, at 1050" "${LOG_DIR}/Hormuz${frames}.log" \
        "^TEST_MAP trigger_message frame=1050 text='Crisis in the strait'$" 1
    check_count "Hormuz ${frames}: no other message" "${LOG_DIR}/Hormuz${frames}.log" "^TEST_MAP trigger_message " 1
    check "Hormuz ${frames}: Crisis turned itself off" "${LOG_DIR}/Hormuz${frames}.log" \
        '^TEST_MAP trigger name="Crisis" on=0 failed=0 '
done
probe="${LOG_DIR}/HormuzProbe.log"
grep -a -E "^TEST_MAP (trigger_variable|ok)" "${probe}" | sed "s/^/  HormuzProbe: /"
check "HormuzProbe: the map ran" "${probe}" "^TEST_MAP ok frames=3330 "
check "HormuzProbe: the same TensionPoints with the probes" "${probe}" "^TEST_MAP trigger_variable name=TensionPoints value=960$"
check "HormuzProbe: the ToxicInfantry and the FlamingInfantry did die inside Center (INFANTRY without SCORE: nothing)" \
    "${probe}" "^TEST_MAP trigger_variable name=UnscoredUnitDeaths value=2$"
check "HormuzProbe: the GLA barracks' hole did die inside Center (REBUILD_HOLE: nothing)" "${probe}" \
    "^TEST_MAP trigger_variable name=HoleDeaths value=1$"
check "HormuzProbe: the civilian shop did die inside Center (no playable side: nothing)" "${probe}" \
    "^TEST_MAP trigger_variable name=NoSideStructureDeaths value=1$"
check "HormuzProbe: debris or hulls did die inside the areas (and added nothing)" "${probe}" \
    "^TEST_MAP trigger_variable name=AreaOtherDeaths value=[1-9][0-9]*$"
check "HormuzProbe: a unit did die outside the areas (and added nothing)" "${probe}" "^TEST_MAP trigger_variable name=OutsideUnitDeaths value=1$"
if (( $(grep -a -c "^TEST_MAP object_event event=object.did_die .* type=GenericDebris " "${probe}") > 0 )); then
    echo "PASS  HormuzProbe: GenericDebris deaths seen"
else
    echo "FAIL  HormuzProbe: no GenericDebris died"
    fail=$((fail + 1))
fi

for map in EndTriggerTypeError EndTriggerBrokenRow; do
    grep -a -E "^(TEST_MAP|\[EndTriggers\])|^exit " "${LOG_DIR}/${map}.log" | sed "s/^/  ${map}: /"
    check "${map}: the game ends at the load" "${LOG_DIR}/${map}.log" "^exit [1-9][0-9]*$"
    check_count "${map}: no game was played" "${LOG_DIR}/${map}.log" "^TEST_MAP ok " 0
done
check "type error: the message" "${LOG_DIR}/EndTriggerTypeError.log" \
    "^\[EndTriggers\] ERROR Error in map '.*endtriggertypeerror\.endmap', trigger \"Type error\" [0-9]+:[0-9]+: .*integer.*boolean"
check "broken row: the message" "${LOG_DIR}/EndTriggerBrokenRow.log" \
    "^\[EndTriggers\] ERROR Error in map '.*endtriggerbrokenrow\.endmap', trigger \"Raw row\" \(triggers row 0\): 3:[0-9]+: "

echo "failed checks: ${fail}"
exit "${fail}"
