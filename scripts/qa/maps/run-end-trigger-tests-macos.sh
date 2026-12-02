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
#     market (30), a DepositAmount written once at map.init (Chem_GLABlackMarket 45), unit.dies
#     counting non-structures, unit.dies counting the deaths inside the map's area InnerPerimeter1
#     (which holds Player_1_Start), the structure deaths there (unit.is_structure) and the deaths
#     inside CombatZone, and a trigger that overflows every 10 s. The area checks only work because a
#     unit.dies trigger runs inside Object::onDie, while the dying unit is still whole.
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
#     without it. (The logic CRC itself is not compared: a save and load changes it on every map, EA
#     maps without END triggers too; checked on the stock Tournament Desert, 02/12/2026.)
#   - EndTriggerTypeError (end-triggers/type-error.etg): a type error ends the game at the load,
#     with the message.
#   - EndTriggerBrokenRow (an empty set plus end-triggers/broken-row.txt as a raw row): a trigger row
#     that does not parse ends the game at the load, with the message.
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
printf 'etg 1\n' > "${PROFILE}/empty.etg"

make_map() {  # name, trigger set, [raw row]
    mkdir -p "${USER_MAPS}/$1"
    "${CLI}" --end-map "${PROFILE}/source/source.map" "$2" "${USER_MAPS}/$1/$1.endmap" ${3:+"$3"} || exit 100
}
make_map EndTriggerTest "${TEST_DIR}/triggers.etg"
make_map EndTriggerTypeError "${TEST_DIR}/type-error.etg"
make_map EndTriggerBrokenRow "${PROFILE}/empty.etg" "${TEST_DIR}/broken-row.txt"

play() {  # map name, log name, extra arguments...
    local map="$1" log="${LOG_DIR}/$2.log"
    shift 2
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      perl -e "alarm ${TIMEOUT_SECONDS}; exec @ARGV" ./run.sh -headless -testMap "${USER_MAPS}/${map}/${map}.endmap" \
          -testMapFrames "${FRAMES}" -testMapSeed 1 "$@" ) > "${log}" 2>&1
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
play EndTriggerTypeError EndTriggerTypeError
play EndTriggerBrokenRow EndTriggerBrokenRow

log="${LOG_DIR}/EndTriggerTest.log"
grep -a -E "^(TEST_MAP|TRIGGER_ERROR)" "${log}" | grep -v -E 'deposit_amount type=(Slth|GC|Demo|Chem|Fake)' | sed "s/^/  EndTriggerTest: /"
check "the map ran" "${log}" "^TEST_MAP ok frames=${FRAMES} "
check "read as an END map file" "${log}" "^TEST_MAP end_map open=yes file=end_map "
check "the triggers are active, every function implemented" "${log}" \
    "^TEST_MAP end_triggers active=yes triggers=7 variables=8 .* missing_functions=-$"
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
