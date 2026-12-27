#!/usr/bin/env bash
# Headless test (macOS): a slot of the map's slot rules whose controller is "map" gets a plain AIPlayer, not the
# skirmish AI (GameNetwork/GameStartSlotRules.h, drivesWithSkirmishAI): it builds nothing and moves nothing by itself,
# its units still fight on their own, and it keeps the slot's difficulty.
#
# Usage:
#   ./scripts/qa/maps/run-map-controller-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# The map is generated (nothing of the game's maps is used, nothing from the game is written into the repository):
#   1. `end-editor-cli --serve` makes "MapController", 3 start positions; start positions 1 and 2 own a power plant
#      at their bases (teamStart1, teamStart2), the first also a War Factory; between them, far from every base, the
#      first owns a Crusader and the second a Battlemaster within the Crusader's range. Python's sqlite3 gives copies of it
#      three slots (the END map format's version 3): slot 1 a human (USA) at start position 3 with its faction's
#      starting objects (so that it is not defeated at once), in team 1; slots 2 and 3 computers at start positions 1
#      and 2, in teams 1 and 2, without starting objects, driven by the map ("MapController") or by the skirmish AI
#      ("SkirmishController");
#   2. the game (-headless -testMap), 1 frame and 9000 frames (5 minutes), the computers easy and hard:
#      - the map's computers are plain AIPlayers of the slots' difficulties;
#      - after 5 minutes they own no object they did not own at the start (they built nothing; the War Factory
#        queues nothing) and every object of theirs that is left stands where it stood, within one pathfinding cell
#        (they moved nothing);
#      - the Crusader of slot 2 fired at the Battlemaster of slot 3 and killed it by itself (no order was given);
#   3. the same slots with the "computer" controller get the skirmish AI (AISkirmishPlayer), as always.
# Logs: logs/map-controller/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 900), AGENT_PORT (default 47816).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-900}"
PORT="${AGENT_PORT:-47816}"
FRAMES=9000
LOG_DIR="${PROJECT_ROOT}/logs/map-controller"
SHOOTER=AmericaTankCrusader
# A tank, not infantry: a Crusader runs infantry over, and would move.
TARGET=ChinaTankBattleMaster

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
place() {  # template, x, y, owner
    send "$(printf 'map.place\t%s\t%s\t%s\t0\t%s' "$1" "$2" "$3" "$4")" > /dev/null
}

send "$(printf 'maps.user\t%s' "${USER_MAPS}")" > /dev/null
texture="$(curl -s "${A}/new_map" | json 'j["new_map"]["texture"]')"
answer="$(send "$(printf 'map.new\tControllerPlain\t240\t200\t30\t10\t%s\t3' "${texture}")")"
plain="${USER_MAPS}/ControllerPlain/ControllerPlain.endmap"
check "map.new: ready, 3 start positions" \
    "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready && -f "${plain}" ]]; echo $?)"
read -r x1 y1 x2 y2 x3 y3 <<<"$(objects | json '" ".join(str(o[k]) for start in (1, 2, 3) for o in j["objects"] if o["start"] == start for k in ("x", "y"))')"
place AmericaPowerPlant "$(python3 -c "print(${x1} + 60)")" "${y1}" teamStart1
place AmericaWarFactory "$(python3 -c "print(${x1} - 80)")" "${y1}" teamStart1
place AmericaPowerPlant "$(python3 -c "print(${x2} + 60)")" "${y2}" teamStart2
# The fight in the middle, between the bases, the Battlemaster 80 from the Crusader (within their guns' range).
read -r mx my <<<"$(python3 -c "print((${x1} + ${x2}) / 2, (${y1} + ${y2}) / 2)")"
place "${SHOOTER}" "$(python3 -c "print(${mx} - 40)")" "${my}" teamStart1
place "${TARGET}" "$(python3 -c "print(${mx} + 40)")" "${my}" teamStart2
distance="$(python3 -c "import math; print(int(min(math.hypot(x - ${mx}, y - ${my}) for x, y in ((${x1}, ${y1}), (${x2}, ${y2}), (${x3}, ${y3})))))")"
check "the fight is far from the bases (${distance} from the nearest start position)" "$([[ "${distance}" -ge 500 ]]; echo $?)"
placed="$(objects | json 'len([o for o in j["objects"] if o["owner"] in ("teamStart1", "teamStart2")])')"
check "5 objects owned by the start positions (${placed})" "$([[ "${placed}" == 5 ]]; echo $?)"
send "map.save_as	ControllerPlain	replace" > /dev/null
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

# The copies with slot rules: the tables and columns the END map writer makes for format version 3 (the reader
# compares them with its own, column by column), the version in the header and map_info.
with_rules() {  # map name, the computers' controller
    local target="${USER_MAPS}/$1/$1.endmap"
    mkdir -p "$(dirname "${target}")"
    python3 -I -c 'import shutil, sqlite3, sys
shutil.copyfile(sys.argv[1], sys.argv[2])
connection = sqlite3.connect(sys.argv[2])
connection.executescript("""
CREATE TABLE "map_slots" ("position" INTEGER PRIMARY KEY NOT NULL, "controller" TEXT NOT NULL,
    "controller_locked" INTEGER NOT NULL, "factions" TEXT NOT NULL, "faction_hidden" INTEGER NOT NULL,
    "difficulty" TEXT NOT NULL, "difficulty_locked" INTEGER NOT NULL, "start_positions" TEXT NOT NULL,
    "teams" TEXT NOT NULL, "starting_objects" TEXT NOT NULL);
CREATE TABLE "map_rules" ("key" TEXT PRIMARY KEY NOT NULL, "value" TEXT NOT NULL);
""")
controller = sys.argv[3]
rows = [
    (0, "human", 1, "FactionAmerica", 0, "", 0, "3", "1", "faction"),
    (1, controller, 1, "FactionAmerica", 0, "medium", 0, "1", "1", "none"),
    (2, controller, 1, "FactionChina", 0, "medium", 0, "2", "2", "none"),
]
connection.executemany("INSERT INTO map_slots VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)", rows)
columns = [row[1] for row in connection.execute("PRAGMA table_info(map_info)")]
if "minimum_end_version" not in columns:
    empty_text = chr(39) * 2
    connection.execute("ALTER TABLE map_info ADD COLUMN \"minimum_end_version\" TEXT NOT NULL DEFAULT " + empty_text)
connection.execute("UPDATE map_info SET format_version = 3, minimum_end_version = ?", ("0.1.7",))
connection.commit()
connection.execute("PRAGMA user_version = 3")
connection.execute("VACUUM")
connection.close()' "${plain}" "${target}" "$2" || { echo "could not add the slot rules" >&2; exit 100; }
    echo "${target}"
}
mapped="$(with_rules MapController map)"
skirmish="$(with_rules SkirmishController computer)"

play() {  # log name, map, frames
    local name="$1"
    local log="${LOG_DIR}/$1.log"
    ( cd "${APP}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio -testMap "$2" \
          -testMapFrames "$3" -testMapSeed 1 -testMapFaction FactionAmerica -testMapStart 3 -testMapTeam 1 -testMapAI 2 -testMapAIFaction 'FactionAmerica;FactionChina' \
          -testMapAIStart '1;2' -testMapAITeam '1;2' -testMapAIDifficulty 'easy;hard' -testMapListObjects '*' \
          -testMapDeathLog -testMapResult -testMapShots "${SHOOTER}" ) > "${log}" 2>&1
    echo "exit $?" >> "${log}"
    grep -a -E "^(TEST_MAP (start|slot|ok|error|death|result)|\[GameStart\])|^exit " "${log}" | sed "s/^/  ${name}: /"
}
# The objects of the map's computers: "id x y" of each list_object line of player_name player1 or player2.
computer_objects() {
    grep -a -E "^TEST_MAP list_object .* player_name='player[12]' " "$1" |
        sed -E 's/^TEST_MAP list_object id=([0-9]+) .* x=([-0-9.]+) y=([-0-9.]+) .*/\1 \2 \3/' | sort
}

# 2. The map's computers.
play MapStart "${mapped}" 1
play MapFiveMinutes "${mapped}" "${FRAMES}"
start_log="${LOG_DIR}/MapStart.log"
log="${LOG_DIR}/MapFiveMinutes.log"
check "map: the runs passed, the game still on after 5 minutes" \
    "$([[ "$(has "${start_log}" '^TEST_MAP ok frames=1 mode=skirmish ')$(has "${log}" "^TEST_MAP ok frames=${FRAMES} mode=skirmish ")$(has "${log}" '^exit 0$')" == 000 ]]; echo $?)"
check "map: slot 2 a plain AIPlayer, easy" \
    "$(has "${log}" '^TEST_MAP slot index=1 .* controller=computer difficulty=easy ai=AIPlayer team=1 local=no$')"
check "map: slot 3 a plain AIPlayer, hard" \
    "$(has "${log}" '^TEST_MAP slot index=2 .* controller=computer difficulty=hard ai=AIPlayer team=2 local=no$')"
computer_objects "${start_log}" > "${LOG_DIR}/start-objects.txt"
computer_objects "${log}" > "${LOG_DIR}/end-objects.txt"
started="$(wc -l < "${LOG_DIR}/start-objects.txt" | tr -d ' ')"
check "map: the computers own the 5 placed objects at the start (${started})" "$([[ "${started}" == 5 ]]; echo $?)"
# Every object left after 5 minutes was there at the start, within one pathfinding cell (10) of where it stood: a unit
# that starts to fight settles on its cell's centre (a few units), a unit that is moved goes much farther.
new_or_moved="$(python3 -I -c 'import math, sys
start = {}
for line in open(sys.argv[1]):
    identifier, x, y = line.split()
    start[identifier] = (float(x), float(y))
count = 0
for line in open(sys.argv[2]):
    identifier, x, y = line.split()
    if identifier not in start or math.hypot(float(x) - start[identifier][0], float(y) - start[identifier][1]) > 10:
        count += 1
print(count)' "${LOG_DIR}/start-objects.txt" "${LOG_DIR}/end-objects.txt")"
left="$(wc -l < "${LOG_DIR}/end-objects.txt" | tr -d ' ')"
check "map: after 5 minutes no new object and none moved (${new_or_moved}; ${left} left, the Battlemaster lost)" \
    "$([[ "${new_or_moved}" == 0 && "${left}" == 4 ]]; echo $?)"
check "map: the War Factory queues nothing (no production line)" \
    "$(if grep -a -q '^TEST_MAP list_production ' "${log}"; then echo 1; else echo 0; fi)"
shooter_id="$(grep -a -E -m1 "^TEST_MAP list_object .* template=${SHOOTER} .* player_name='player1' " "${start_log}" | sed -E 's/^TEST_MAP list_object id=([0-9]+) .*/\1/')"
check "map: the Crusader of slot 2 fired by itself" "$(has "${log}" "^TEST_MAP shot frame=[0-9]+ object=${shooter_id} ")"
check "map: the Crusader of slot 2 killed the Battlemaster of slot 3" \
    "$(has "${log}" "^TEST_MAP death frame=[0-9]+ victim=[0-9]+ template=${TARGET} owner=player2 killer=${shooter_id} killer_template=${SHOOTER} ")"

# 3. The same slots driven by the skirmish AI.
play Skirmish "${skirmish}" 30
log="${LOG_DIR}/Skirmish.log"
check "skirmish: the run passed" "$(has "${log}" '^TEST_MAP ok frames=30 ')"
check "skirmish: slots 2 and 3 have the skirmish AI of their difficulties" \
    "$([[ "$(has "${log}" '^TEST_MAP slot index=1 .* difficulty=easy ai=AISkirmishPlayer ')$(has "${log}" '^TEST_MAP slot index=2 .* difficulty=hard ai=AISkirmishPlayer ')" == 00 ]]; echo $?)"

echo "-- ${fail} failed"
exit "${fail}"
