#!/usr/bin/env bash
# Headless test (macOS): polygon triggers made in the END Editor are the areas the game's END
# triggers link (area("Name")).
#
# Usage:
#   ./scripts/qa/maps/run-editor-area-test-macos.sh [GeneralsXZH.app] [end-editor-cli]
#
# Everything is driven the way an AI agent drives the editor: `end-editor-cli --serve` (the agent
# server without a window) and curl, by text. From a stock map of the game's MapsZH.big (Tournament
# Desert, with the EA scripts of end-triggers/setup.json: a ranger at Player_1_Start that an EA
# script kills at 20 s; nothing from the game is written into the repository):
#   1. polygon.create "Strait" (a square around Player_1_Start) and "Kharg" (far from it), from
#      coordinates; GET /map/polygons reads them back with their points;
#   2. a trigger "Strait deaths" counting the deaths inside area("Strait") and one counting those in
#      area("Kharg"), each written whole in one command (triggers.set_text with the trigger's text,
#      its line breaks written \n in the one command line): the editor's checker has no error (both
#      names are known); a trigger naming area("Nowhere") is an error of the checker (the control),
#      then deleted;
#   3. map.save as an END map into the user Maps folder of a throwaway profile, then the game
#      (-headless -testMap, 900 frames = 30 s, seed 1): the triggers are active with both areas linked
#      (links=2), DeathsInStrait = 1
#      (the ranger died inside the editor's area: "Strait" was linked to that polygon trigger) and
#      DeathsInKharg = 0.
# Logs: logs/editor-areas/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals), PLAY_TIMEOUT seconds (default 300), AGENT_PORT (default 47811).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:-${HOME}/GeneralsX/Apps/GeneralsXZH.app}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
PORT="${AGENT_PORT:-47811}"
FRAMES=900
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
TEST_DIR="${PROJECT_ROOT}/scripts/qa/maps/end-triggers"
LOG_DIR="${PROJECT_ROOT}/logs/editor-areas"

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
mkdir -p "${USER_MAPS}/EditorAreas" "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${PROFILE}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
mkdir -p "${PROFILE}/source"
python3 -I "${TOOL}" "${PROFILE}/stock.map" "${PROFILE}/source/source.map" "${TEST_DIR}/setup.json" || exit 100

fail=0
pass() { echo "PASS  $1"; }
failed() { echo "FAIL  $1"; fail=$((fail + 1)); }
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then pass "$1"; else failed "$1"; fi
}

# The editor without a window, its agent server on PORT.
"${CLI}" "${ZH_DATA}" --base "${GEN_DATA}" --db "${PROFILE}/store.sqlite" --serve "${PORT}" > "${LOG_DIR}/editor.log" 2>&1 &
SERVER=$!
A="http://127.0.0.1:${PORT}"
for _ in $(seq 1 120); do
    curl -s -m 2 "${A}/state" > /dev/null 2>&1 && break
    sleep 0.5
done
send() {  # one command line (a line break inside an argument written \n); prints the answer
    curl -s -m 120 -X POST "${A}/command" --data-binary "$1" | tee -a "${LOG_DIR}/agent.log"
    echo >> "${LOG_DIR}/agent.log"
}
json() {  # JSON on stdin, a Python expression of `j`
    python3 -I -c "import json, sys; j = json.load(sys.stdin); print($1)"
}

answer="$(send "$(printf 'map.open\t%s' "${PROFILE}/source/source.map")")"
check "the agent opened the map" "$([[ "$(json 'j["ok"] and j["state"]["map"]["state"]' <<<"${answer}")" == ready ]]; echo $?)"
start="$(curl -s "${A}/map/objects" | json '" ".join(str(round(o[k])) for o in j["objects"] if o["start"] == 1 for k in ("x", "y"))')"
read -r sx sy <<<"${start}"
check "Player_1_Start found at ${sx},${sy}" "$([[ -n "${sx}" && -n "${sy}" ]]; echo $?)"

# 1. Two polygon triggers from coordinates.
strait="$((sx - 80)),$((sy - 80));$((sx + 80)),$((sy - 80));$((sx + 80)),$((sy + 80));$((sx - 80)),$((sy + 80))"
kharg="$((sx + 400)),$((sy + 400));$((sx + 520)),$((sy + 400));$((sx + 460)),$((sy + 520))"
answer="$(send "$(printf 'polygon.create\tStrait\t%s' "${strait}")")"
check "polygon.create Strait: the answer names it" "$([[ "$(json 'j.get("polygon_trigger", 0) > 0' <<<"${answer}")" == True ]]; echo $?)"
answer="$(send "$(printf 'polygon.create\tKharg\t%s' "${kharg}")")"
check "polygon.create Kharg" "$([[ "$(json 'j["ok"]' <<<"${answer}")" == True ]]; echo $?)"
answer="$(send "$(printf 'polygon.create\tStrait\t0,0;10,0;10,10')")"
check "a second Strait is refused (409, the name is in use)" \
    "$([[ "$(json 'j["error"] + " " + j["note"]' <<<"${answer}")" == "error:refused The name 'Strait' is in use"* ]]; echo $?)"
listed="$(curl -s "${A}/map/polygons?search=strait")"
check "GET /map/polygons?search=strait: Strait with its 4 points, an area, added" \
    "$([[ "$(json '[(p["name"], p["kind"], p["added"], len(p["points"])) for p in j["polygon_triggers"]]' <<<"${listed}")" == "[('Strait', 'area', True, 4)]" ]]; echo $?)"
echo "  Strait: $(json 'j["polygon_triggers"][0]["points"]' <<<"${listed}")"

# 2. Triggers that name them; the checker knows both; an unknown name is its error.
send $'triggers.category.add\tAreas' > /dev/null
send $'triggers.variable.add\tDeathsInStrait\tinteger\t0' > /dev/null
send $'triggers.variable.add\tDeathsInKharg\tinteger\t0' > /dev/null
for area in Strait Kharg; do
    # The whole trigger in one command, as the Triggers tab's Text view applies it: the text's line
    # breaks are written \n (in single quotes bash keeps the backslash), so the command is one line.
    send "$(printf 'triggers.add\tAreas\t%s deaths' "${area}")" > /dev/null
    text='trigger "AREA deaths" category "Areas" {\n  events {\n    object.did_die()\n  }\n'
    text+='  conditions {\n    area.contains(area("AREA"), event.object())\n  }\n'
    text+='  actions {\n    set DeathsInAREA = DeathsInAREA + 1\n  }\n}\n'
    answer="$(send "$(printf 'triggers.set_text\t%s deaths\t%s' "${area}" "${text//AREA/${area}}")")"
    lines="$(curl -s "${A}/map/triggers/${area}%20deaths" | json '" ".join(l["kind"] for l in j["trigger"]["lines"])')"
    check "the trigger \"${area} deaths\" has its event, condition and action, set in one command (${lines})" \
        "$([[ "$(json 'j["ok"]' <<<"${answer}")" == True && "$(wc -w <<<"${lines}")" -ge 3 ]]; echo $?)"
done
errors="$(curl -s "${A}/map/triggers" | json 'len(j["errors"])')"
check "the checker has no error: area(\"Strait\") and area(\"Kharg\") are this map's" "$([[ "${errors}" == 0 ]]; echo $?)"
echo "  $(curl -s "${A}/map/triggers.etg" | json 'j["text"]' | grep -E 'area|trigger')"
send $'triggers.add\tAreas\tNowhere' > /dev/null
send "$(printf 'triggers.line.add\tNowhere\tevents/0\tobject.did_die()')" > /dev/null
send "$(printf 'triggers.line.add\tNowhere\tconditions/0\tarea.contains(area("Nowhere"), event.object())')" > /dev/null
nowhere="$(curl -s "${A}/map/triggers" | json '" | ".join(e["message"] for e in j["errors"])')"
echo "  the control: ${nowhere}"
check "the control: area(\"Nowhere\") is an error of the checker" "$([[ "${nowhere}" == *Nowhere* ]]; echo $?)"
send $'triggers.delete\tNowhere' > /dev/null

# 3. Saved as an END map; the game plays it.
target="${USER_MAPS}/EditorAreas/EditorAreas.endmap"
answer="$(send "$(printf 'map.save\t%s' "${target}")")"
check "saved as ${target##*/}" "$([[ -f "${target}" ]]; echo $?)"
kill "${SERVER}" 2>/dev/null
wait "${SERVER}" 2>/dev/null
SERVER=""

log="${LOG_DIR}/EditorAreas.log"
( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -testMap "${target}" \
      -testMapFrames "${FRAMES}" -testMapSeed 1 ) > "${log}" 2>&1
echo "exit $?" >> "${log}"
grep -a -E "^(TEST_MAP (ok|error|end_triggers |trigger_variable|trigger )|TRIGGER_ERROR|\[EndTriggers\])" "${log}" | sed "s/^/  game: /"
line() { grep -a -E -q "$1" "${log}"; echo $?; }
check "the map ran" "$(line "^TEST_MAP ok frames=${FRAMES} ")"
check "its END triggers are active, both areas linked (2 triggers, 2 variables, 2 links)" \
    "$(line "^TEST_MAP end_triggers active=yes triggers=2 variables=2 instructions=[0-9]+ links=2 ")"
check "DeathsInStrait = 1: the ranger died inside the editor's area Strait" "$(line "^TEST_MAP trigger_variable name=DeathsInStrait value=1$")"
check "DeathsInKharg = 0" "$(line "^TEST_MAP trigger_variable name=DeathsInKharg value=0$")"
check "no trigger failed" "$([[ "$(grep -a -c "^TRIGGER_ERROR " "${log}")" == 0 ]]; echo $?)"

echo "-- ${fail} failed"
exit "${fail}"
