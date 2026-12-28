#!/usr/bin/env bash
# Headless test (macOS): a map's starting money per slot and its general's powers off (the END map format's version 4:
# map_slots.starting_money, map_rules general_powers; GameLogic, Player::grantedSciencePurchasePoints).
#
# Usage:
#   ./scripts/qa/maps/run-map-start-money-general-powers-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# The map is generated (nothing of the game's maps is used, nothing from the game is written into the repository):
#   1. `end-editor-cli --serve` makes "MoneyPlain", 3 start positions, and saves it; then the editor's own commands
#      (map.slots.*, map.rules.set: what the Slots section of Map Properties sends) give it three slots of USA, each at
#      its start position: slot 1 the human with starting money 0, slot 2 a computer with 7000, slot 3 a computer with
#      the lobby's money, and the general's powers off; the editor saves it as "MoneyRules". GET /map/slots and the
#      saved file (format version 4) are checked;
#   2. the game (-headless -testMap) on MoneyRules: each player starts with its slot's money (0, 7000) or the
#      lobby's (the default starting cash; checked after MoneyPlain's run, 4., whose numbers it is compared with:
#      EA's skirmish scripts give a hard computer more on any map), at rank 1 without a general's point; the human's purchase of a general's
#      power (-testMapPurchaseScience, the general's powers window's message) is not possible and the logic refuses
#      it; after the run no player has a point, a rank above 1 or a bought power (the computers never bought one); the
#      map list's MapCache.ini keeps the money and the rule;
#   3. a save and a load on MoneyRules: the load gives the saved CRC and every frame's and object's CRC after it are
#      those of the run without the load;
#   4. MoneyPlain plays as always: everyone starts with the lobby's money, at rank 1 with a general's point, the
#      human buys the power, the computers buy theirs.
# Logs: logs/map-start-money-general-powers/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47816).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47816}"
FRAMES=300
PURCHASE_FRAME=60
SAVE_FRAME=150
SCIENCE=SCIENCE_PaladinTank
LOG_DIR="${PROJECT_ROOT}/logs/map-start-money-general-powers"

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
count() { grep -a -c -E "$2" "$1"; }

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

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
answer="$(send "$(printf 'map.new\tMoneyPlain\t200\t160\t30\t10\t%s\t3' "${texture}")")"
plain="${USER_MAPS}/MoneyPlain/MoneyPlain.endmap"
check "map.new: ready, 3 start positions" \
    "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready && -f "${plain}" ]]; echo $?)"
send "map.save_as	MoneyPlain	replace" > /dev/null

target="${USER_MAPS}/MoneyRules/MoneyRules.endmap"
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
set_slot 0 controller human controller_locked 1 factions FactionAmerica start_positions 1 starting_money 0
set_slot 1 controller computer controller_locked 1 factions FactionAmerica start_positions 2 starting_money 7000
set_slot 2 controller computer controller_locked 1 factions FactionAmerica start_positions 3
answer="$(send "$(printf 'map.slots.set\t1\tstarting_money\tlots')")"
check "editor: a starting money that is no number is taken, and its problem shown" \
    "$([[ "$(curl -s "${A}/map/slots" | json 'j["slot_rules"]["problem"]')" == *"starting_money: 'lots' is not a number from 0 to 2147483647"* ]]; echo $?)"
set_slot 1 starting_money 7000
send "$(printf 'map.rules.set\tgeneral_powers\toff')" > /dev/null
slots="$(curl -s "${A}/map/slots" | json '"|".join(" ".join(str(s[k]) for k in ("position", "controller", "start_positions", "starting_money")) for s in j["slot_rules"]["slots"]) + " rules=" + ",".join(r["key"] + "=" + r["value"] for r in j["slot_rules"]["rules"]) + " problem=" + j["slot_rules"]["problem"]')"
echo "  editor: ${slots}"
check "editor: the slots' money and the general's powers off, set by its commands, nothing wrong with them" \
    "$([[ "${slots}" == "0 human 1 0|1 computer 2 7000|2 computer 3  rules=general_powers=off problem=" ]]; echo $?)"
answer="$(send "map.save_as	MoneyRules	replace")"
check "editor: saved as MoneyRules" "$([[ "$(json 'j["ok"]' <<<"${answer}")" == True && -f "${target}" ]]; echo $?)"
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""
saved="$(python3 -I -c 'import sqlite3, sys
connection = sqlite3.connect(sys.argv[1])
version = connection.execute("SELECT format_version FROM map_info").fetchone()[0]
money = ",".join(row[0] for row in connection.execute("SELECT starting_money FROM map_slots ORDER BY position"))
rules = ",".join(key + "=" + value for key, value in connection.execute("SELECT key, value FROM map_rules"))
print(f"version={version} money={money} rules={rules}")' "${target}")"
check "editor: the saved file is format version 4 with the money and the rule (${saved})" \
    "$([[ "${saved}" == "version=4 money=0,7000, rules=general_powers=off" ]]; echo $?)"

play() {  # log name, map, more game arguments
    local name="$1"
    local log="${LOG_DIR}/$1.log"
    local map="$2"
    shift 2
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "${map}" \
          -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapTeam 0 -testMapAI 2 -testMapAIFaction 'FactionAmerica;FactionAmerica' \
          -testMapAIDifficulty 'Hard;Hard' -testMapStart 1 -testMapAIStart '2;3' "$@" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^(TEST_MAP (slot_money|general|purchase_science|save_load|ok|error)|\[GameStart\])|^exit " "${log}" | sed "s/^/  ${name}: /"
}
money_of() { grep -a -E -m1 "^TEST_MAP slot_money index=$2 " "$1" | sed -E 's/.* money=([0-9]+) .*/\1/'; }

# 2. The game by the map's rules.
log="${LOG_DIR}/Rules.log"
play Rules "${target}" -testMapPurchaseScience "${SCIENCE},${PURCHASE_FRAME}"
check "rules: passed" "$(has "${log}" "^TEST_MAP ok frames=${FRAMES} mode=skirmish ")"
check "rules: exit 0" "$(has "${log}" '^exit 0$')"
check "rules: everyone starts at rank 1 without a general's point" \
    "$([[ "$(count "${log}" '^TEST_MAP slot_money index=[0-2] .* rank=1 general_points=0$')" == 3 ]]; echo $?)"
check "rules: the human cannot buy the general's power" \
    "$(has "${log}" "^TEST_MAP purchase_science frame=${PURCHASE_FRAME} science=${SCIENCE} points=0 capable=no$")"
check "rules: after the run nobody has a point, a rank above 1 or a bought power (the computers bought none)" \
    "$([[ "$(count "${log}" '^TEST_MAP general index=[0-9]+ rank=1 general_points=0 powers=-$')" -ge 3 && "$(count "${log}" '^TEST_MAP general index=[0-9]+ ' )" == "$(count "${log}" '^TEST_MAP general index=[0-9]+ rank=1 general_points=0 powers=-$')" ]]; echo $?)"

cache="${USER_MAPS}/MapCache.ini"
cp "${cache}" "${LOG_DIR}/MapCache.ini" 2>/dev/null
entry="$(awk 'tolower($0) ~ /^mapcache .*_2fmoneyrules_2fmoneyrules_2eendmap$/ { inside = 1; next } inside && /^end/ { exit } inside' \
    "${cache}" 2>/dev/null)"
check "map list: MapCache.ini has MoneyRules' slots with their money and the general's powers rule" \
    "$([[ "$(grep -c -E '^ *mapSlot = ' <<<"${entry}")" == 3 && "$(grep -c -E '^ *mapSlot = 1 .* 7000 *$' <<<"${entry}")" == 1 && "$(grep -c -E '^ *mapRule = general_powers +off *$' <<<"${entry}")" == 1 ]]; echo $?)"

# 3. A save and a load on MoneyRules.
crcLines() {
    grep -a -E "^TEST_MAP (frame_crc|object_crc) " "${LOG_DIR}/$1.log"
}
play RulesPlain "${target}" -testMapCrcLog "$((SAVE_FRAME + 1))-${FRAMES}"
play RulesSaved "${target}" -testMapCrcLog "$((SAVE_FRAME + 1))-${FRAMES}" -testMapSaveFrame "${SAVE_FRAME}"
check "save/load: the load at frame ${SAVE_FRAME} gives the saved CRC" \
    "$(has "${LOG_DIR}/RulesSaved.log" "^TEST_MAP save_load frame=${SAVE_FRAME} loaded_frame=${SAVE_FRAME} crc_before=([0-9A-F]{8}) crc_after=\1 ")"
first="$(diff <(crcLines RulesPlain) <(crcLines RulesSaved) | grep -a -m1 -E '^[<>]' | cut -c1-160)"
check "save/load: every frame's and object's CRC after the load are those without it${first:+ (first difference: ${first})}" \
    "$([[ -n "$(crcLines RulesPlain)" && -z "${first}" ]]; echo $?)"
check "save/load: after the load still nobody has a point or a bought power" \
    "$([[ "$(count "${LOG_DIR}/RulesSaved.log" '^TEST_MAP general index=[0-9]+ ' )" == "$(count "${LOG_DIR}/RulesSaved.log" '^TEST_MAP general index=[0-9]+ rank=1 general_points=0 powers=-$')" && "$(count "${LOG_DIR}/RulesSaved.log" '^TEST_MAP general index=')" -ge 3 ]]; echo $?)"

# 4. The same map without the rules.
log="${LOG_DIR}/Plain.log"
play Plain "${plain}" -testMapPurchaseScience "${SCIENCE},${PURCHASE_FRAME}"
check "plain: passed" "$(has "${log}" "^TEST_MAP ok frames=${FRAMES} mode=skirmish ")"
# The money as the first frame leaves it: EA's skirmish scripts give a hard computer more (doGiveMoney) on any map,
# so a computer's money is its starting money and that same gift.
lobby="$(money_of "${log}" 0)"
gift=$(( $(money_of "${log}" 1) - lobby ))
check "plain: the human starts with the lobby's money (${lobby}), each computer with it and the skirmish scripts' gift (${gift})" \
    "$([[ "${lobby}" =~ ^[1-9][0-9]*$ && "${gift}" -ge 0 && "$(money_of "${log}" 2)" == "$((lobby + gift))" ]]; echo $?)"
rules="${LOG_DIR}/Rules.log"
check "rules: the human starts with its slot's 0, the first computer with 7000, the second with the lobby's (each computer with the gift)" \
    "$([[ "$(money_of "${rules}" 0) $(money_of "${rules}" 1) $(money_of "${rules}" 2)" == "0 $((7000 + gift)) $((lobby + gift))" ]]; echo $?)"
check "plain: everyone starts at rank 1 with a general's point" \
    "$([[ "$(count "${log}" '^TEST_MAP slot_money index=[0-2] .* rank=1 general_points=1$')" == 3 ]]; echo $?)"
check "plain: the human can buy the general's power" \
    "$(has "${log}" "^TEST_MAP purchase_science frame=${PURCHASE_FRAME} science=${SCIENCE} points=1 capable=yes$")"
check "plain: the human has bought it" "$(has "${log}" "^TEST_MAP general index=[0-9]+ .* powers=([A-Za-z_0-9]+;)*${SCIENCE}(;|$)")"
check "plain: the computers bought theirs" \
    "$([[ "$(count "${log}" '^TEST_MAP general index=[0-9]+ .* powers=SCIENCE_')" -ge 3 ]]; echo $?)"

echo "-- ${fail} failed"
exit "${fail}"
