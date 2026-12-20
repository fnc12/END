#!/usr/bin/env bash
# Every road segment is drawn where it is (W3DRoadBuffer; the owner's playtest of Bay of Pigs, 16/12/2026: a strip of
# road across the grass of base 5's lobe, there or not as the camera moved). Checked in a real windowed game:
# -testMapRoads prints, whenever they change, how many road segments the terrain draws and how many have a part drawn
# farther than twice their width from the stretch between their ends ("TEST_MAP roads frame=... segments=...
# misplaced=... farthest=..."); -testMapCameraAt holds the camera over the map for the screenshots.
#
#   ./scripts/qa/maps/run-road-draw-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# 1. Bay of Pigs (ROAD_CHECKS_DATA or MENU_CHECKS_DATA: a folder with "Bay of Pigs/Bay of Pigs.endmap", as
#    build_bay_of_pigs_map.py writes it): the camera over base 5's lobe (where the owner saw the strip), along its road
#    and over the city. Before: two street segments at (2265,3022), where a main road ends 11 units from a crossing,
#    were drawn from one side of the map to the other (misplaced=2, farthest about 6000): the crossing shortened the
#    short piece until it doubled back, and the miter of its sides with the next segment's, almost parallel, met
#    thousands of units away. The segments are culled by their ends, so the strip showed only when those were in the
#    drawn part of the map.
# 2. Tournament City (Zero Hour's own map with roads): none misplaced either.
# Each check: the game ran, the camera went to every point, the map has roads, and no report has a misplaced one.
# The game's screenshots at each point go to <out dir> (road-<map>-<n>.png). The game runs windowed at the given size
# (default 1920 1080): it takes the screen, so only on a machine nobody uses (the gui-sandbox VM:
# MENU_CHECKS=../maps/run-road-draw-checks-macos.sh MENU_CHECKS_DATA=<the map's parent>
# scripts/qa/menus/run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1920 1080"), never on someone's desktop.
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail
RUN_WITH_TIMEOUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../ci" && pwd)/run-with-timeout.sh"  # the game run with a time limit

APP="${1:?usage: run-road-draw-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-road-draw-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
MAP_DATA="${ROAD_CHECKS_DATA:-${MENU_CHECKS_DATA:-}}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${MAP_DATA}/Bay of Pigs/Bay of Pigs.endmap" ]] || { echo "no 'Bay of Pigs/Bay of Pigs.endmap' in '${MAP_DATA}'" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
fail=0
FIRST_FRAME=90  # the first camera move, 3 s into the game
STEP_FRAMES=120  # 4 s at each point
HOLD_FRAMES=5  # the camera is put back on its point this often (a windowed game in a VM may scroll by itself)

expect() {  # expect <description> <actual> <expected>
    if [[ "$2" == "$3" ]]; then
        echo "PASS  $1 ($2)"
    else
        echo "FAIL  $1 (got '$2', expected '$3')"
        fail=$((fail + 1))
    fi
}

play() {  # play <name> <map> <start> <"x,y" points...>: the map windowed, the camera at each point in turn; log
    # <out>/<name>.log, the game's screenshot in the middle of each stay
    local name="$1" map="$2" start="$3" user="${WORK}/$1"
    shift 3
    local cameras="" clicks="@game,2" index=0 point
    local frame
    for point in "$@"; do
        for ((frame = 0; frame < STEP_FRAMES; frame += HOLD_FRAMES)); do
            cameras+="${cameras:+;}${point},$((FIRST_FRAME + index * STEP_FRAMES + frame))"
        done
        index=$((index + 1))
    done
    # The game's clock: the first move comes about FIRST_FRAME / 30 s after "@game", then one every STEP_FRAMES / 30 s.
    clicks+=";@screenshot,$(awk "BEGIN {print ${FIRST_FRAME} / 30 + ${STEP_FRAMES} / 60}")"
    for ((point = 1; point < index; point++)); do
        clicks+=";@screenshot,$(awk "BEGIN {print ${STEP_FRAMES} / 30}")"
    done
    # The game's frames may run slower than 30 a second: the quit waits for the last stay to end.
    clicks+=";@quit,$((STEP_FRAMES / 30 + 6))"
    mkdir -p "${user}/Maps"
    cp -R "${MAP_DATA}/Bay of Pigs" "${user}/Maps/"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" >"${user}/Options.ini"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        "${RUN_WITH_TIMEOUT}" "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio \
        -testMap "${map/#@user/${user}}" -testMapFaction FactionAmerica -testMapAI 1 -testMapStart "${start}" \
        -testMapSeed 1 -testMapCameraAt "${cameras}" -testMapRoads -shellClicks "${clicks}" >"${OUT}/${name}.log" 2>&1
    rm -f "${OUT}/road-${name}-"*.png
    index=0
    while IFS= read -r shot; do
        index=$((index + 1))
        mv "${shot}" "${OUT}/road-${name}-${index}.png"
    done < <(find "${user}" -name '*sshot_*.png' | sort)
    check "${name}" "$#"
}

check() {  # check <name> <points>: the reports of that run
    local log="${OUT}/$1.log"
    expect "$1: the camera went to every point" "$(grep -a -c '^TEST_MAP camera_at ' "${log}")" "$(($2 * STEP_FRAMES / HOLD_FRAMES))"
    local reports
    reports="$(grep -a '^TEST_MAP roads ' "${log}")"
    expect "$1: the map has roads" "$(awk '{for (i = 1; i <= NF; i++) {split($i, kv, "="); v[kv[1]] = kv[2]}
        if (v["segments"] > 0) n++} END {print (n > 0 ? "yes" : "no")}' <<<"${reports}")" "yes"
    expect "$1: no road segment drawn far from where it is (misplaced segments)" "$(awk '{for (i = 1; i <= NF; i++)
        {split($i, kv, "="); v[kv[1]] = kv[2]} if (v["misplaced"] + 0 > n) n = v["misplaced"] + 0} END {print n + 0}' <<<"${reports}")" "0"
    sed 's/^/      /' <<<"${reports}" | tail -3
}

# 1. Bay of Pigs from base 5 (the owner's, bottom left): the lobe north-west of the base where he saw the strip (from
# where the crossing at (2265,3022) is in the drawn part of the map: before, the strip crossed the screen), the lobe
# from farther, the base and its road north-east, the crossing itself, the middle.
play bay-of-pigs "@user/Maps/Bay of Pigs/Bay of Pigs.endmap" 5 \
    1700,2495 1500,2295 1100,1900 1670,1320 2265,3022 3000,3000
# 2. Tournament City, over its streets.
play tournament-city "Maps\\Tournament City\\Tournament City.map" 1 600,600 1200,1200 1800,1800

echo "Failed checks: ${fail}"
exit "${fail}"
