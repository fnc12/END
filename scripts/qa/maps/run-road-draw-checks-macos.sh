#!/usr/bin/env bash
# Every road in view is drawn, wherever the camera is (W3DRoadBuffer; the owner's playtest of Bay of Pigs, 16/12/2026:
# the road from base 5 came and went as the camera moved). Checked in a real windowed game: -testMapCameraAt moves the
# camera over the map, -testMapRoads prints, whenever they change, how many road segments are in the drawn part of the
# map and how many went into the road buffers ("TEST_MAP roads frame=... visible=... drawn=...").
#
#   ./scripts/qa/maps/run-road-draw-checks-macos.sh <END.app or GeneralsXZH.app> <out dir> [width height]
#
# 1. Bay of Pigs (ROAD_CHECKS_DATA or MENU_CHECKS_DATA: a folder with "Bay of Pigs/Bay of Pigs.endmap", as
#    build_bay_of_pigs_map.py writes it): the camera at base 5, along its road to the city and over the other bases.
#    Before: a road type's buffers had GameData's fixed size (MaxRoadVertex 3000, MaxRoadIndex 5000) and the segments
#    past it were left out, which ones depending on the part of the map in view (drawn < visible).
# 2. Tournament City (Zero Hour's own map with roads): the same over its streets, nothing left out either.
# Each check: the game ran, the camera went to every point, roads were in view, and every report has drawn = visible.
# The game's screenshots at each point go to <out dir> (road-<map>-<n>.png). The game runs windowed at the given size
# (default 1920 1080): it takes the screen, so only on a machine nobody uses (the gui-sandbox VM:
# MENU_CHECKS=../maps/run-road-draw-checks-macos.sh MENU_CHECKS_DATA=<the map's parent>
# scripts/qa/menus/run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1920 1080"), never on someone's desktop.
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH). Exit code: the number of failed checks.
set -uo pipefail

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
    for point in "$@"; do
        cameras+="${cameras:+;}${point},$((FIRST_FRAME + index * STEP_FRAMES))"
        index=$((index + 1))
    done
    # The game's clock: the first move comes about FIRST_FRAME / 30 s after "@game", then one every STEP_FRAMES / 30 s.
    clicks+=";@screenshot,$(awk "BEGIN {print ${FIRST_FRAME} / 30 + ${STEP_FRAMES} / 60}")"
    for ((point = 1; point < index; point++)); do
        clicks+=";@screenshot,$(awk "BEGIN {print ${STEP_FRAMES} / 30}")"
    done
    clicks+=";@quit,1"
    mkdir -p "${user}/Maps"
    cp -R "${MAP_DATA}/Bay of Pigs" "${user}/Maps/"
    printf 'Resolution = %s %s\n' "${WIDTH}" "${HEIGHT}" >"${user}/Options.ini"
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${user}" \
        perl -e 'alarm shift; exec @ARGV' "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio \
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
    expect "$1: the camera went to every point" "$(grep -a -c '^TEST_MAP camera_at ' "${log}")" "$2"
    expect "$1: roads were in view" "$(grep -a '^TEST_MAP roads ' "${log}" | grep -a -q -v ' visible=0 ' && echo yes)" "yes"
    local left_out
    left_out="$(grep -a '^TEST_MAP roads ' "${log}" |
        awk '{for (i = 1; i <= NF; i++) {split($i, kv, "="); v[kv[1]] = kv[2]} if (v["drawn"] != v["visible"]) n++}
             END {print n + 0}')"
    expect "$1: every road segment in view drawn (reports with some left out)" "${left_out}" "0"
    grep -a '^TEST_MAP roads ' "${log}" | awk '{for (i = 1; i <= NF; i++) {split($i, kv, "="); v[kv[1]] = kv[2]}
        if (v["drawn"] != v["visible"]) print "      " $0}' | head -10
}

# 1. Bay of Pigs from base 5 (the owner's, bottom left): the base, along its road north-east to the junction and the
# city, the middle, the other bases, back to his road.
play bay-of-pigs "@user/Maps/Bay of Pigs/Bay of Pigs.endmap" 5 \
    1307,1307 1650,1650 1921,1921 2300,2300 3000,3000 4692,4692 2554,4811 1188,3445 3445,1188 1650,1650
# 2. Tournament City, over its streets.
play tournament-city "Maps\\Tournament City\\Tournament City.map" 1 \
    600,600 1200,1200 1800,1800 2400,2400 1200,2400 2400,1200 1800,600 600,1800

echo "Failed checks: ${fail}"
exit "${fail}"
