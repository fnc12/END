#!/usr/bin/env bash
# Headless test (macOS): the start of a game obeys the map's slot rules (map_slots, GameNetwork/GameStartSlotRules.h).
#
# Usage:
#   ./scripts/qa/maps/run-map-slot-rules-start-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# The map is generated (nothing of the game's maps is used, nothing from the game is written into the repository):
#   1. `end-editor-cli --serve` makes "SlotRulesPlain", 2 start positions, with a power plant owned by each start
#      position (teamStart1, teamStart2), and saves it; then the editor's own commands (map.slots.*, map.rules.set:
#      what the Slots section of Map Properties sends) give it three slots and victory by the triggers, and the
#      editor saves it as "SlotRules" (the END map format's version 3): slot 1 a human of USA (hidden) without a start
#      position or starting objects, in team 1 or 2; slots 2 and 3 computers the map drives, of USA, China or GLA, at
#      start position 1 or 2, in team 1 and team 2, without starting objects. GET /map/slots and the saved file are
#      checked;
#   2. the game (-headless -testMap, two seeds, the AI factions random) reads the rules from its map list (MapCache,
#      the lobby's slot rules): no Command Center and no dozer anywhere, each computer has its start position's power
#      plant, the human has no start position, the computers start at 1 and 2, their random factions are the slot's,
#      the local player's camera starts at its ally's start position, and the run passes although the human owns
#      nothing; the map list's MapCache.ini keeps the slots and the rule;
#   3. a wrong setup is refused at the load, the way a broken map is (the "[GameStart] ERROR" line, the game exits,
#      no game is played): a team the human's slot does not offer, a faction a computer's slot does not offer;
#   4. the same map without slot rules plays as always: the local player and the AI get their Command Centers and
#      dozers, the local player starts at 1 and its camera there.
# Logs: logs/map-slot-rules-start/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47815).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47815}"
FRAMES=30
LOG_DIR="${PROJECT_ROOT}/logs/map-slot-rules-start"
BUILDING=AmericaPowerPlant
BASE_FACTIONS='^Faction(America|China|GLA)$'

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a GeneralsXZH app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

PROFILE="$(mktemp -d)"
SERVER=""
cleanup() {
    [[ -n "${SERVER}" ]] && kill "${SERVER}" 2>/dev/null
    rm -rf "${PROFILE}"
}
trap cleanup EXIT
USER_MAPS="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH/Maps"
mkdir -p "${USER_MAPS}" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

fail=0
pass() { echo "PASS  $1"; }
failed() { echo "FAIL  $1"; fail=$((fail + 1)); }
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then pass "$1"; else failed "$1"; fi
}
has() { grep -a -E -q "$2" "$1"; echo $?; }
has_none() { if grep -a -E -q "$2" "$1"; then echo 1; else echo 0; fi; }
value() { grep -a -E -m1 "$2" "$1" | sed -E "s/$3/\\1/"; }  # log, line, sed expression with one group

# 1. The map, by the editor's agent commands.
"${CLI}" "${ZH_DATA}" --base "${GEN_DATA}" --db "${PROFILE}/store.sqlite" --serve "${PORT}" > "${LOG_DIR}/editor.log" 2>&1 &
SERVER=$!
A="http://127.0.0.1:${PORT}"
for _ in $(seq 1 120); do
    curl -s -m 2 "${A}/state" > /dev/null 2>&1 && break
    sleep 0.5
done
send() {  # one command line; prints the answer
    curl -s -m 300 -X POST "${A}/command" --data-binary "$1" | tee -a "${LOG_DIR}/agent.log"
    echo >> "${LOG_DIR}/agent.log"
}
json() {  # JSON on stdin, a Python expression of `j`
    python3 -I -c "import json, sys; j = json.load(sys.stdin); print($1)"
}
objects() { curl -s "${A}/map/objects"; }

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
answer="$(send "$(printf 'map.new\tSlotRulesPlain\t160\t120\t30\t10\t%s\t2' "${texture}")")"
plain="${USER_MAPS}/SlotRulesPlain/SlotRulesPlain.endmap"
check "map.new: ready, 2 start positions" \
    "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready && -f "${plain}" ]]; echo $?)"
for start in 1 2; do
    at="$(objects | json '" ".join(str(o[k]) for o in j["objects"] if o["start"] == '"${start}"' for k in ("x", "y"))')"
    read -r x y <<<"${at}"
    send "$(printf 'map.place\t%s\t%s\t%s\t0\tteamStart%s' "${BUILDING}" "$(python3 -c "print(${x} + 60)")" "${y}" "${start}")" > /dev/null
done
placed="$(objects | json 'sorted(o["owner"] for o in j["objects"] if o["template"] == "'"${BUILDING}"'")')"
check "a ${BUILDING} owned by each start position (${placed})" \
    "$([[ "${placed}" == "['teamStart1', 'teamStart2']" ]]; echo $?)"
send "map.save_as	SlotRulesPlain	replace" > /dev/null

# The same map with slot rules, set by the editor's commands (what the Slots section of Map Properties sends) and saved
# by the editor as SlotRules: the END map format's version 3 with map_slots and map_rules.
target="${USER_MAPS}/SlotRules/SlotRules.endmap"
set_slot() {  # position, then column and value pairs
    local position="$1"
    shift
    while [[ $# -gt 0 ]]; do
        send "$(printf 'map.slots.set\t%s\t%s\t%s' "${position}" "$1" "$2")" > /dev/null
        shift 2
    done
}
for _ in 0 1 2; do
    send "map.slots.add" > /dev/null
done
set_slot 0 controller human controller_locked 1 factions FactionAmerica faction_hidden 1 start_positions none \
    teams '1;2' starting_objects none
for slot in 1 2; do
    set_slot "${slot}" controller map controller_locked 1 factions 'FactionAmerica;FactionChina;FactionGLA' \
        difficulty medium start_positions '1;2' teams "${slot}" starting_objects none
done
send "$(printf 'map.rules.set\tvictory\ttriggers')" > /dev/null
slots="$(curl -s "${A}/map/slots" | json '"|".join(" ".join(str(s[k]) for k in ("position", "controller", "controller_locked", "factions", "faction_hidden", "difficulty", "start_positions", "teams", "starting_objects")) for s in j["slot_rules"]["slots"]) + " rules=" + ",".join(r["key"] + "=" + r["value"] for r in j["slot_rules"]["rules"]) + " problem=" + j["slot_rules"]["problem"]')"
echo "  editor: ${slots}"
expected_slots="0 human True FactionAmerica True  none 1;2 none|1 map True FactionAmerica;FactionChina;FactionGLA False medium 1;2 1 none|2 map True FactionAmerica;FactionChina;FactionGLA False medium 1;2 2 none rules=victory=triggers problem="
check "editor: the three slots and victory by the triggers, set by its commands, nothing wrong with them" \
    "$([[ "${slots}" == "${expected_slots}" ]]; echo $?)"
answer="$(send "map.save_as	SlotRules	replace")"
check "editor: saved as SlotRules" "$([[ "$(json 'j["ok"]' <<<"${answer}")" == True && -f "${target}" ]]; echo $?)"
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""
saved="$(python3 -I -c 'import sqlite3, sys
connection = sqlite3.connect(sys.argv[1])
version = connection.execute("SELECT format_version FROM map_info").fetchone()[0]
slots = connection.execute("SELECT count(*) FROM map_slots").fetchone()[0]
rules = ",".join(key + "=" + value for key, value in connection.execute("SELECT key, value FROM map_rules"))
print(f"version={version} slots={slots} rules={rules}")' "${target}")"
check "editor: the saved file is format version 3 with the slots and the rule (${saved})" \
    "$([[ "${saved}" == "version=3 slots=3 rules=victory=triggers" ]]; echo $?)"

play() {  # log name, map, more game arguments
    local name="$1"
    local log="${LOG_DIR}/$1.log"
    local map="$2"
    shift 2
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${map}" \
          -testMapFrames "${FRAMES}" -testMapListObjects '*' "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^(TEST_MAP (start|slot|slot_start|starting_camera|ok|error)|\[GameStart\])|^exit " "${log}" | sed "s/^/  ${name}: /"
}

# 2. The game by the slot rules.
for seed in 1 7; do
    name="Rules${seed}"
    log="${LOG_DIR}/${name}.log"
    play "${name}" "${target}" -testMapSeed "${seed}" -testMapTeam 1 -testMapAI 2 -testMapAIFaction 'Random;Random' \
        -testMapAITeam '1;2'
    check "${name}: the run passed (the human owns nothing)" "$(has "${log}" "^TEST_MAP ok frames=${FRAMES} mode=skirmish .* local_objects=0 ")"
    check "${name}: exit 0" "$(has "${log}" '^exit 0$')"
    check "${name}: three slots: the human and two computers" \
        "$([[ "$(grep -a -c -E '^TEST_MAP slot index=[0-2] ' "${log}")" == 3 ]] && grep -a -q -E '^TEST_MAP slot index=0 .* controller=human .* team=1 local=yes$' "${log}" && grep -a -q -E '^TEST_MAP slot index=1 .* controller=computer .* team=1 local=no$' "${log}" && grep -a -q -E '^TEST_MAP slot index=2 .* controller=computer .* team=2 local=no$' "${log}"; echo $?)"
    check "${name}: the human's faction is the map's" "$(has "${log}" '^TEST_MAP slot index=0 .* faction=FactionAmerica ')"
    for slot in 1 2; do
        faction="$(value "${log}" "^TEST_MAP slot index=${slot} " '.* faction=([^ ]+) .*')"
        check "${name}: slot $((slot + 1))'s random faction is one of its own (${faction})" \
            "$([[ "${faction}" =~ ${BASE_FACTIONS} ]]; echo $?)"
    done
    check "${name}: the human has no start position" "$(has "${log}" '^TEST_MAP slot_start index=0 start=-$')"
    first="$(value "${log}" '^TEST_MAP slot_start index=1 ' '.* start=([0-9-]+)$')"
    second="$(value "${log}" '^TEST_MAP slot_start index=2 ' '.* start=([0-9-]+)$')"
    check "${name}: the computers start at 1 and 2 (${first}, ${second})" \
        "$([[ "${first}${second}" == 12 || "${first}${second}" == 21 ]]; echo $?)"
    check "${name}: the camera starts at the ally's start position (${first})" \
        "$(has "${log}" "^TEST_MAP starting_camera waypoint=Player_${first}_Start$")"
    check "${name}: no Command Center and no dozer (or GLA worker)" \
        "$(has_none "${log}" '^TEST_MAP list_object .* template=[A-Za-z_]*(CommandCenter|Dozer|Worker)[A-Za-z_]* ')"
    owners="$(grep -a -E "^TEST_MAP list_object .* template=${BUILDING} " "${log}" | sed -E "s/.* player_name='([^']*)'.*/\\1/" | sort | tr '\n' ' ')"
    check "${name}: each computer has its start position's ${BUILDING} (${owners})" \
        "$([[ "$(wc -w <<<"${owners}" | tr -d ' ')" == 2 && "${owners}" != *player0* ]]; echo $?)"
    check "${name}: the start position objects: 2 given, none to the human" \
        "$(has "${log}" '^TEST_MAP ok .* start_owned_local=0 start_owned=2 start_owned_skipped=0$')"
done

# The map list's cache (MapCache.ini in the user Maps folder, written by the runs above) keeps the rules the editor
# saved, so the lobbies know them without opening the map.
cache="${USER_MAPS}/MapCache.ini"
cp "${cache}" "${LOG_DIR}/MapCache.ini" 2>/dev/null
# Its entries are named by the path, '/' and '.' written _2F and _2E.
entry="$(awk 'tolower($0) ~ /^mapcache .*_2fslotrules_2fslotrules_2eendmap$/ { inside = 1; next } inside && /^end/ { exit } inside' \
    "${cache}" 2>/dev/null)"
check "map list: MapCache.ini has SlotRules' three slots and its victory rule" \
    "$([[ "$(grep -c -E '^ *mapSlot = ' <<<"${entry}")" == 3 && "$(grep -c -E '^ *mapRule = victory +triggers *$' <<<"${entry}")" == 1 ]]; echo $?)"

# 3. Setups the rules refuse.
refused() {  # log name, the problem's words
    local log="${LOG_DIR}/$1.log"
    check "$1: refused with the rule's words" \
        "$(has "${log}" "^\[GameStart\] ERROR Error in map '.*slotrules\.endmap': $2$")"
    check "$1: the game ends at the load" "$(has "${log}" '^exit [1-9][0-9]*$')"
    check "$1: no game was played" "$(has_none "${log}" '^TEST_MAP ok ')"
}
play BadTeam "${target}" -testMapSeed 1 -testMapTeam 3 -testMapAI 2 -testMapAITeam '1;2'
refused BadTeam "The map's slot 1 does not offer team 3\."
play BadFaction "${target}" -testMapSeed 1 -testMapTeam 1 -testMapAI 2 -testMapAITeam '1;2' \
    -testMapAIFaction 'FactionAmericaAirForceGeneral;FactionGLA'
refused BadFaction "The map's slot 2 does not offer this faction\."

# 4. The same map without slot rules.
log="${LOG_DIR}/Plain.log"
play Plain "${plain}" -testMapSeed 1 -testMapTeam 1 -testMapAI 1 -testMapStart 1 -testMapAIStart 2 \
    -testMapAIFaction FactionChina
check "plain: passed" "$(has "${log}" "^TEST_MAP ok frames=${FRAMES} mode=skirmish ")"
check "plain: the local player at start position 1, the AI at 2" \
    "$([[ "$(has "${log}" '^TEST_MAP slot_start index=0 start=1$')$(has "${log}" '^TEST_MAP slot_start index=1 start=2$')" == 00 ]]; echo $?)"
check "plain: the camera at start position 1" "$(has "${log}" '^TEST_MAP starting_camera waypoint=Player_1_Start$')"
centers="$(grep -a -c -E "^TEST_MAP list_object .* template=[A-Za-z]*CommandCenter " "${log}")"
dozers="$(grep -a -c -E "^TEST_MAP list_object .* template=[A-Za-z]*Dozer " "${log}")"
check "plain: two Command Centers and two dozers (${centers}, ${dozers})" "$([[ "${centers}" == 2 && "${dozers}" == 2 ]]; echo $?)"

echo "-- ${fail} failed"
exit "${fail}"
