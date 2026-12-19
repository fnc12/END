#!/usr/bin/env bash
# Headless checks of a packaged END.app (the player release, docs/HOWTO/END-RELEASE.md), as a player starts it: a
# throwaway HOME with no CNC_* variables, the game data only where the game must find it by itself.
#
#   ./scripts/qa/release/run-release-check-macos.sh <END.app> [old GeneralsXZH.app or END.app]
#
# 1. Without any game data the game stops with exit code 3 and says it did not find Zero Hour (no crash).
# 2. With the data in a CrossOver bottle's Steam library (a link to this machine's data) the game finds it, logs
#    "[END] END <end-version.txt> (<commit>)", and plays "Straight to Hormuz" from its own EndMaps.big as an
#    official map (TEST_MAP map_name ... official=yes).
# 3. A save of that game names the END version (TEST_MAP save_load ... end_version='END ...'), and it loads with the
#    same logic CRC.
# 4. With an old build given: its save of the same game (game state version 2, no END version) loads in END.app with
#    an empty END version, the same logic CRC at the load, and the same CRC at the end as the old build's own run.
# Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH), only linked into the throwaway HOME.
# Logs: logs/release-check/. Exit code: the number of failed checks.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:?usage: run-release-check-macos.sh <END.app> [old app]}"
OLD_APP="${2:-}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
LOG_DIR="${PROJECT_ROOT}/logs/release-check"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
VERSION="$(head -1 "${PROJECT_ROOT}/end-version.txt" | tr -d '[:space:]')"
MAP_NAME="Straight to Hormuz"
OFFICIAL_MAP="Maps\\${MAP_NAME}\\${MAP_NAME}.endmap"

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
mkdir -p "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log
fail=0

check() {  # check <description> <command...>
    local description="$1"
    shift
    if "$@" > /dev/null 2>&1; then
        echo "PASS  ${description}"
    else
        echo "FAIL  ${description}"
        fail=$((fail + 1))
    fi
}

play() {  # play <log> <home> <app> <args...>: the game with no CNC_* variables and that HOME
    local log="$1" home="$2" app="$3"
    shift 3
    env -u CNC_GENERALS_ZH_PATH -u CNC_GENERALS_PATH -u CNC_GENERALS_INSTALLPATH -u CNC_ZH_INSTALLPATH \
        -u GENERALSX_ASSET_PATH HOME="${home}" GENERALSX_USER_DATA_DIR="${home}/user" \
        "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" "${app}/Contents/MacOS/run.sh" -headless -noaudio "$@" \
        > "${log}" 2>&1
}

line() {  # line <log> <extended regex>: the log has such a line
    grep -a -E -q "$2" "$1"
}

# 1. No data anywhere.
mkdir -p "${WORK}/empty"
play "${LOG_DIR}/no-data.log" "${WORK}/empty" "${APP}" -testMap "${OFFICIAL_MAP}" -testMapFrames 10
code=$?
check "without game data: exit code 3 (got ${code})" test "${code}" -eq 3
check "without game data: the log says Zero Hour was not found" line "${LOG_DIR}/no-data.log" '^\[END\] Zero Hour data not found'

# 2. The data in a CrossOver bottle's Steam library.
HOME_DIR="${WORK}/player"
STEAM_COMMON="${HOME_DIR}/Library/Application Support/CrossOver/Bottles/Steam/drive_c/Program Files (x86)/Steam/steamapps/common"
mkdir -p "${STEAM_COMMON}"
ln -s "${ZH_DATA}" "${STEAM_COMMON}/Command & Conquer Generals - Zero Hour"
play "${LOG_DIR}/official-map.log" "${HOME_DIR}" "${APP}" -testMap "${OFFICIAL_MAP}" -testMapFrames 120 -testMapSeed 1 \
    -testMapAI 3 -testMapSaveFrame 60
code=$?
grep -a -E "^\[END\]|^TEST_MAP (map_name|save_load|logic_crc|ok|error)" "${LOG_DIR}/official-map.log" | sed 's/^/  /'
check "the game names its version: END ${VERSION} (<commit>)" line "${LOG_DIR}/official-map.log" "^\[END\] END ${VERSION//./\\.} \([~0-9a-f]{9,10}\)$"
check "the game found the data in the CrossOver bottle" line "${LOG_DIR}/official-map.log" '^\[END\] Zero Hour data: .*\(CrossOver bottle\)$'
check "\"${MAP_NAME}\" is an official map" line "${LOG_DIR}/official-map.log" "^TEST_MAP map_name lookup='MAP:StraightToHormuz' name='${MAP_NAME} \(4\)' official=yes$"
check "the map plays (exit code ${code})" test "${code}" -eq 0
check "the save names the END version and loads with the same CRC" line "${LOG_DIR}/official-map.log" \
    "^TEST_MAP save_load frame=60 loaded_frame=60 crc_before=([0-9A-F]{8}) crc_after=\1 .* end_version='END ${VERSION//./\\.} \("

# 4. A save of an older build (game state version 2) still loads.
if [[ -n "${OLD_APP}" ]]; then
    OLD_HOME="${WORK}/old"
    mkdir -p "${OLD_HOME}/user/Maps/${MAP_NAME}"
    unzip_map="${OLD_HOME}/user/Maps/${MAP_NAME}/${MAP_NAME}.endmap"
    python3 -I - "${APP}/Contents/Resources/EndMaps.big" "${unzip_map}" <<'EOF'
import sys
data = open(sys.argv[1], "rb").read()
count = int.from_bytes(data[8:12], "big")
position = 16
for _ in range(count):
    offset = int.from_bytes(data[position:position + 4], "big")
    size = int.from_bytes(data[position + 4:position + 8], "big")
    end = data.index(b"\0", position + 8)
    name = data[position + 8:end].decode("latin-1")
    position = end + 1
    if name.replace("\\", "/").lower().endswith("/straight to hormuz.endmap"):  # EndMaps.big holds more maps
        open(sys.argv[2], "wb").write(data[offset:offset + size])
EOF
    old_args=(-testMap "${unzip_map}" -testMapFrames 120 -testMapSeed 1 -testMapAI 3 -testMapSaveFrame 60)
    CNC_GENERALS_ZH_PATH="${ZH_DATA}" HOME="${OLD_HOME}" GENERALSX_USER_DATA_DIR="${OLD_HOME}/user" \
        "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" "${OLD_APP}/Contents/MacOS/run.sh" -headless -noaudio "${old_args[@]}" \
        > "${LOG_DIR}/old-build.log" 2>&1
    old_crc="$(grep -a -E -o '^TEST_MAP logic_crc frame=120 crc=[0-9A-F]{8}' "${LOG_DIR}/old-build.log" | sed 's/.*crc=//')"
    mkdir -p "${HOME_DIR}/user/Save" "${HOME_DIR}/user/Maps/${MAP_NAME}"
    cp "${OLD_HOME}/user/Save/TestMapSaveLoad.sav" "${HOME_DIR}/user/Save/OldBuild.sav" 2>/dev/null
    cp "${unzip_map}" "${HOME_DIR}/user/Maps/${MAP_NAME}/"
    new_map="${HOME_DIR}/user/Maps/${MAP_NAME}/${MAP_NAME}.endmap"
    play "${LOG_DIR}/old-save.log" "${HOME_DIR}" "${APP}" -testMap "${new_map}" -testMapFrames 120 -testMapSeed 1 -testMapAI 3 \
        -testMapSaveFrame 60 -testMapLoadFile OldBuild.sav
    grep -a -E "^TEST_MAP (save_load|logic_crc|ok|error)" "${LOG_DIR}/old-save.log" | sed 's/^/  /'
    check "the old build saved its game (CRC ${old_crc:-none})" test -n "${old_crc}"
    check "the old save loads, with no END version and the same CRC" line "${LOG_DIR}/old-save.log" \
        "^TEST_MAP save_load frame=60 loaded_frame=60 crc_before=([0-9A-F]{8}) crc_after=\1 file='OldBuild.sav' end_version=''$"
    check "the game goes on from the old save as the old build did" line "${LOG_DIR}/old-save.log" "^TEST_MAP logic_crc frame=120 crc=${old_crc:-none}$"
fi

echo "Failed checks: ${fail}"
exit "${fail}"
