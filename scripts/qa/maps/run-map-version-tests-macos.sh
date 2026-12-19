#!/usr/bin/env bash
# The END map format version as the oldest END that can play a map (END @feature fnc12 17/12/2026,
# end_map::FormatVersionRule), and the LAN lobby that keeps END builds apart (GameNetwork/EndLobbyBuild.h), on macOS.
#
#   ./scripts/qa/maps/run-map-version-tests-macos.sh <END.app or GeneralsXZH.app> [end-editor-cli] [older END.app]
#
# Maps (from Tournament Desert, MapsZH.big; nothing of the game in the repository), made by end-editor-cli --end-map:
#   - VersionPlain: no new feature, format version 1 (what every END reads, the maps of before byte for byte);
#   - VersionClip: the map-animations test's clip and map.ini (ExtendModule), format version 2;
#   - VersionFuture: VersionClip with its header saying version 99 and its map_info.minimum_end_version 9.9.9, a map of
#     an END to come (END @feature fnc12 18/12/2026);
#   - VersionUnsaid: the same without minimum_end_version, as a newer END's file that does not say which END it needs.
# Checks of this build:
#   1. the header's version (PRAGMA user_version) of each file: 1, 2;
#   2. -listMaps: VersionPlain and VersionClip are in Unofficial Maps; VersionFuture is listed there by its folder's
#      name with "needs END 9.9.9 or newer" (LIST_MAPS needs_newer_end), not left out unseen; VersionUnsaid with
#      "needs a newer END";
#   3. -testMap VersionFuture: refused as a map the game does not have, the game exits by itself (no crash);
# with an older END.app (the release before, e.g. 0.1.5 from endrts.com), what it does with the maps it cannot know:
#   4. -listMaps: VersionClip is left out ("not a map the game can read"), VersionPlain listed;
#   5. -testMap VersionClip: refused, the game exits by itself;
# and the lobby, over a local development END relay (END_SERVER_BINARY, default ~/Desktop/sources/end-server/build/
# end-server; skipped when there is none), each pair headless in one relay room:
#   6. this build hosts VersionClip, the same build joins without the map: it gets it (the map transfer of a version 2
#      map), both play 300 frames, their CRCs agree;
#   7. the joiner says it is another build (-lanTestEndBuild): it refuses the host's game (EV of another build),
#      "[LAN] join refused", the game never starts;
#   8. the host says it is another build: the same refusal by the joiner.
# (The host's own refusal of an older END's join request, whose END fields are stack garbage, is a unit test,
# Tests/Catch2/end_lobby_build_tests.cpp: the relay never puts two builds in one room, so no pair here can reach it.)
# Logs: logs/map-version/. Exit code: number of failed checks.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:?usage: run-map-version-tests-macos.sh <app> [end-editor-cli] [older END.app]}"
CLI="${2:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
OLD_APP="${3:-}"
SERVER="${END_SERVER_BINARY:-${HOME}/Desktop/sources/end-server/build/end-server}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-300}"
TOOL="${PROJECT_ROOT}/scripts/qa/maps/add_map_scripts.py"
ANIMATIONS="${PROJECT_ROOT}/scripts/qa/maps/map-animations"
LOG_DIR="${PROJECT_ROOT}/logs/map-version"

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

WORK="$(mktemp -d)"
server_pid=""
cleanup() {
    [[ -n "${server_pid}" ]] && kill "${server_pid}" 2> /dev/null
    rm -rf "${WORK}"
}
trap cleanup EXIT
mkdir -p "${LOG_DIR}" "${WORK}/source" "${WORK}/maps"
rm -f "${LOG_DIR}"/*.log

fail=0
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then echo "PASS  $1"; else echo "FAIL  $1"; fail=$((fail + 1)); fi
}
has() {  # log, extended regular expression: 0 when a line matches
    grep -a -q -E "$2" "$1"
    echo $?
}
lacks() {
    ! grep -a -q -E "$2" "$1"
    echo $?
}

python3 -I "${TOOL}" --extract "${ZH_DATA}/MapsZH.big" 'Maps\Tournament Desert\Tournament Desert.map' "${WORK}/stock.map" \
    || { echo "could not read Tournament Desert from MapsZH.big" >&2; exit 100; }
python3 -I "${TOOL}" --extract "${GEN_DATA}/W3D.big" 'Art\W3D\AIRNGR_DTA.W3D' "${WORK}/AIRNGR_DTA.W3D" \
    || { echo "could not read AIRNGR_DTA.W3D from W3D.big" >&2; exit 100; }
printf 'etg 1\n' > "${WORK}/empty.etg"

make_map() {  # name, with the clip and map.ini (yes/no)
    local source="${WORK}/source/$1"
    mkdir -p "${source}" "${WORK}/maps/$1"
    python3 -I "${TOOL}" "${WORK}/stock.map" "${source}/$1.map" "${ANIMATIONS}/scripts.json" > /dev/null || exit 100
    if [[ "$2" == yes ]]; then
        cp "${ANIMATIONS}/map.ini" "${source}/map.ini"
        mkdir -p "${source}/art/w3d"
        # The clip under a name of its own, as run-map-animation-tests-macos.sh makes it.
        python3 -I -c 'import struct, sys
data = bytearray(open(sys.argv[1], "rb").read())
assert struct.unpack_from("<I", data, 0)[0] == 0x200 and struct.unpack_from("<I", data, 8)[0] == 0x201
data[20:36] = b"ENDTESTFALL".ljust(16, b"\0")
open(sys.argv[2], "wb").write(data)' "${WORK}/AIRNGR_DTA.W3D" "${source}/art/w3d/endtestfall.w3d" || exit 100
    fi
    "${CLI}" --end-map "${source}/$1.map" "${WORK}/empty.etg" "${WORK}/maps/$1/$1.endmap" > /dev/null || exit 100
}
make_map VersionPlain no
make_map VersionClip yes
# The maps of an END to come, changed with Python's sqlite3 (the file stays a rollback journal database of 4096 byte
# pages, as the format's).
make_future_map() {  # name, SQL
    mkdir -p "${WORK}/maps/$1"
    python3 -I -c 'import shutil, sqlite3, sys
shutil.copyfile(sys.argv[1], sys.argv[2])
connection = sqlite3.connect(sys.argv[2])
connection.executescript(sys.argv[3] + "; PRAGMA user_version = 99;")
connection.close()' "${WORK}/maps/VersionClip/VersionClip.endmap" "${WORK}/maps/$1/$1.endmap" "$2" || exit 100
}
make_future_map VersionFuture "UPDATE map_info SET minimum_end_version = '9.9.9'"
make_future_map VersionUnsaid "ALTER TABLE map_info DROP COLUMN minimum_end_version; VACUUM"

header_version() {
    python3 -I -c 'import sys; print(int.from_bytes(open(sys.argv[1], "rb").read()[60:64], "big"))' "$1"
}
check "1. VersionPlain is format version 1" "$([[ "$(header_version "${WORK}/maps/VersionPlain/VersionPlain.endmap")" == 1 ]]; echo $?)"
check "1. VersionClip is format version 2 (a clip and ExtendModule)" \
    "$([[ "$(header_version "${WORK}/maps/VersionClip/VersionClip.endmap")" == 2 ]]; echo $?)"

game() {  # app, log, user data folder, arguments...
    local app="$1" log="$2" user="$3"
    shift 3
    mkdir -p "${user}/Maps" "${WORK}/home"
    ( cd "${app}/Contents/MacOS" && CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${WORK}/home" \
      GENERALSX_USER_DATA_DIR="${user}" "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio "$@" ) \
      > "${log}" 2>&1
    echo "exit $?" >> "${log}"
}

USER_DATA="${WORK}/user"
mkdir -p "${USER_DATA}/Maps"
cp -R "${WORK}/maps/"* "${USER_DATA}/Maps/"
# VersionPlain and VersionClip carry the same name (Tournament Desert's), and a list shows one map per name, so
# the lists are made of two folders: VersionPlain alone, VersionClip with VersionFuture (whose name nobody reads).
for list_user in plain new; do
    mkdir -p "${WORK}/list-${list_user}/Maps"
done
cp -R "${WORK}/maps/VersionPlain" "${WORK}/list-plain/Maps/"
cp -R "${WORK}/maps/VersionClip" "${WORK}/maps/VersionFuture" "${WORK}/maps/VersionUnsaid" "${WORK}/list-new/Maps/"
list_maps() {  # app, log: -listMaps of both folders into one log
    game "$1" "$2.plain" "${WORK}/list-plain" -listMaps
    game "$1" "$2.new" "${WORK}/list-new" -listMaps
    cat "$2.plain" "$2.new" > "$2"
    rm -f "$2.plain" "$2.new"
}
log="${LOG_DIR}/list-maps.log"
list_maps "${APP}" "${log}"
grep -a -E "^LIST_MAPS (map|needs_newer_end|rejected) tab=Unofficial" "${log}" | sed 's/^/  /'
check "2. -listMaps ran" "$(has "${log}" "^LIST_MAPS ok ")"
check "2. VersionPlain is listed" "$(has "${log}" "^LIST_MAPS map tab=Unofficial .*file='.*versionplain\.endmap'")"
check "2. VersionClip is listed" "$(has "${log}" "^LIST_MAPS map tab=Unofficial .*file='.*versionclip\.endmap'")"
check "2. VersionFuture is listed as 'VersionFuture - needs END 9.9.9 or newer'" \
    "$(has "${log}" "^LIST_MAPS map tab=Unofficial players=0 name='VersionFuture - needs END 9\.9\.9 or newer' file='.*versionfuture\.endmap'")"
check "2. VersionUnsaid (no minimum_end_version) is listed as 'VersionUnsaid - needs a newer END'" \
    "$(has "${log}" "^LIST_MAPS map tab=Unofficial players=0 name='VersionUnsaid - needs a newer END' file='.*versionunsaid\.endmap'")"
check "1. VersionClip says it needs END 0.1.6" \
    "$([[ "$(python3 -I -c 'import sqlite3, sys; print(sqlite3.connect(sys.argv[1]).execute("SELECT minimum_end_version FROM map_info").fetchone()[0])' "${WORK}/maps/VersionClip/VersionClip.endmap")" == 0.1.6 ]]; echo $?)"
check "2. ... and marked as not playable" "$(has "${log}" "^LIST_MAPS needs_newer_end tab=Unofficial file='.*versionfuture\.endmap'")"
check "2. ... with its version in the log" "$(has "${log}" "needs a newer END: END map format version 99, this END reads up to 2")"

log="${LOG_DIR}/play-future.log"
game "${APP}" "${log}" "${USER_DATA}" -testMap "${USER_DATA}/Maps/VersionFuture/VersionFuture.endmap" -testMapFrames 30
check "3. -testMap VersionFuture is refused" "$(has "${log}" "^TEST_MAP error: map .*not found")"
check "3. ... and the game exits by itself (exit 1, no crash, no timeout)" "$(has "${log}" "^exit 1$")"

if [[ -n "${OLD_APP}" ]]; then
    log="${LOG_DIR}/older-list-maps.log"
    list_maps "${OLD_APP}" "${log}"
    grep -a -E "^LIST_MAPS (map|rejected) tab=Unofficial" "${log}" | sed 's/^/  older END: /'
    check "4. the older END lists VersionPlain" "$(has "${log}" "^LIST_MAPS map tab=Unofficial .*file='.*versionplain\.endmap'")"
    check "4. the older END leaves VersionClip out ('not a map the game can read')" \
        "$(has "${log}" "^LIST_MAPS rejected tab=Unofficial file='.*versionclip\.endmap' reason='not a map the game can read")"
    log="${LOG_DIR}/older-play-clip.log"
    game "${OLD_APP}" "${log}" "${USER_DATA}" -testMap "${USER_DATA}/Maps/VersionClip/VersionClip.endmap" -testMapFrames 30
    check "5. the older END refuses to play VersionClip" "$(has "${log}" "^TEST_MAP error: map .*not found")"
    check "5. ... and exits by itself (exit 1, no crash)" "$(has "${log}" "^exit 1$")"
fi

if [[ ! -x "${SERVER}" ]]; then
    echo "SKIP  6-8: no END relay server at ${SERVER} (END_SERVER_BINARY)"
    echo "failed checks: ${fail}"
    exit "${fail}"
fi

PORT=$((18790 + RANDOM % 1000))
URL="ws://127.0.0.1:${PORT}/relay"
cat > "${WORK}/server.json" << JSON
{"environment": "development", "public_host": "localhost", "listen_host": "127.0.0.1", "listen_port": ${PORT},
 "database_path": "${WORK}/server.sqlite", "log_level": "info",
 "authentication": {"development_login": {"enabled": true, "password": ""},
                    "sessions": {"requests_per_minute": 600, "request_burst": 100}}}
JSON
"${SERVER}" --config "${WORK}/server.json" > "${LOG_DIR}/server.log" 2>&1 &
server_pid=$!
for _ in $(seq 50); do
    curl -s "http://127.0.0.1:${PORT}/status" > /dev/null && break
    sleep 0.2
done

pair() {  # name, frames, host's extra arguments, joiner's extra arguments
    local name="$1" frames="$2" host_extra="$3" join_extra="$4"
    local host_user="${WORK}/${name}-host" join_user="${WORK}/${name}-join"
    mkdir -p "${host_user}/Maps" "${join_user}/Maps"
    cp -R "${WORK}/maps/VersionClip" "${host_user}/Maps/"
    # shellcheck disable=SC2086
    game "${APP}" "${LOG_DIR}/${name}-host.log" "${host_user}" -onlineServer "${URL}" -lanTest host -lanTestName Host \
        -lanTestMap versionclip -lanTestPlayers 2 -lanTestFrames "${frames}" -lanTestTimeout 60 -lanTestCRCInterval 50 \
        -lanTestSeed 1 ${host_extra} &
    local host_job=$!
    sleep 6
    # shellcheck disable=SC2086
    game "${APP}" "${LOG_DIR}/${name}-join.log" "${join_user}" -onlineServer "${URL}" -lanTest join -lanTestName Joiner \
        -lanTestFrames "${frames}" -lanTestTimeout 60 -lanTestCRCInterval 50 ${join_extra}
    wait "${host_job}"
}

pair same 300 "" ""
host="${LOG_DIR}/same-host.log"
join="${LOG_DIR}/same-join.log"
check "6. same build: the host played 300 frames" "$(has "${host}" "^LAN_TEST ok ")"
check "6. same build: the joiner played 300 frames" "$(has "${join}" "^LAN_TEST ok ")"
check "6. ... on the map it got from the host (a version 2 map transferred)" "$(has "${join}" "\[MapFiles\] mounted 'art/w3d/endtestfall\.w3d'")"
check "6. ... with the same CRCs" "$([[ -n "$(grep -a '^LAN_TEST crc ' "${host}")" && \
    "$(grep -a '^LAN_TEST crc ' "${host}")" == "$(grep -a '^LAN_TEST crc ' "${join}")" ]]; echo $?)"

pair joiner-other 120 "" "-lanTestEndBuild END-test-another-build"
join="${LOG_DIR}/joiner-other-join.log"
check "7. a joiner of another build refuses the host's game" "$(has "${join}" "^\[LAN\] join refused: the host is another END build")"
check "7. ... and no game starts" "$(lacks "${join}" "^LAN_TEST start")"

pair host-other 120 "-lanTestEndBuild END-test-another-build" ""
join="${LOG_DIR}/host-other-join.log"
check "8. the joiner refuses a host of another build" \
    "$(has "${join}" "^\[LAN\] join refused: the host is another END build \('END-test-another-build'")"
check "8. ... and no game starts" "$(lacks "${join}" "^LAN_TEST start")"

echo "failed checks: ${fail}"
exit "${fail}"
