#!/usr/bin/env bash
# Play one replay headless and write what happened in it to a SQLite database (-replayTrace,
# GeneralsMD GameLogic/ReplayTrace.h; tables: Core/Libraries/Source/ReplayTraceStore/src/schema.h).
#
#   ./scripts/qa/replays/trace-replay-macos.sh <replay.rep> [out.trace.sqlite] [game arguments...]
#
# Default output: <replay name>.trace.sqlite in the current folder; the game's log goes next to it
# (<out>.log). Read it with scripts/qa/replays/trace_summary.py (timeline, deaths per area and player,
# a map image) or turn it into compact text with trace_text.py; any SQL works too (sqlite3 <out>).
#
# The game: END_APP (default /Applications/END.app, the installed END) or any GeneralsXZH.app.
# The run uses a throwaway profile (HOME is redirected to a temp folder): your settings, maps and replays
# are only copied from, never written. Maps are copied from your user Maps folder (the replay's map must
# be there) and from MAPS_DIR if set. Game data: ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals (or
# CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH). Extra game arguments (after the output) are passed on, e.g.
# -replayTracePositions 300 (positions of everything that moved every 10 s; and in the table movements every unit on
# its way somewhere or blocked: its goal, its path's end, its victim, its AI state) or -replayTraceAll
# (projectiles too). Defaults added here: -replayTraceTerrain 100 (the ground for the map image).
# Old-format replays (4-byte wide chars) are converted on the fly. Exit code: the game's.
#
# Linux and Windows: the same game arguments work there (see scripts/qa/replays/run-replay-tests-linux.sh
# and run-replay-tests-windows.ps1 for how to start the game headless with a throwaway profile):
#   <game> -headless -replay <file.rep> -replayTrace <out.trace.sqlite> [-replayTraceTerrain 100]
set -uo pipefail

if [[ $# -lt 1 ]]; then
    sed -n '2,20p' "$0" | sed 's/^# \{0,1\}//'
    exit 100
fi
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
REPLAY="$1"
NAME="$(basename "${REPLAY}")"
OUT="${2:-${PWD}/${NAME%.rep}.trace.sqlite}"
shift $(( $# >= 2 ? 2 : 1 ))
APP="${END_APP:-/Applications/END.app}"
CONVERTER="${PROJECT_ROOT}/scripts/replays/convert_wchar32_replay.py"
OWNER_DATA="${HOME}/Library/Application Support/GeneralsX/GeneralsZH"

[[ -f "${REPLAY}" ]] || { echo "no replay ${REPLAY}" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not a game app: ${APP} (set END_APP)" >&2; exit 100; }
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
mkdir -p "$(dirname "${OUT}")"
OUT="$(cd "$(dirname "${OUT}")" && pwd)/$(basename "${OUT}")"
LOG="${OUT}.log"

PROFILE="$(mktemp -d)"
trap 'rm -rf "${PROFILE}"' EXIT
USER_DATA="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH"
mkdir -p "${USER_DATA}/Maps" "${USER_DATA}/Replays"
[[ -d "${OWNER_DATA}/Maps" ]] && cp -R "${OWNER_DATA}/Maps/." "${USER_DATA}/Maps/"
[[ -n "${MAPS_DIR:-}" && -d "${MAPS_DIR}" ]] && cp -R "${MAPS_DIR}/." "${USER_DATA}/Maps/"
python3 -I "${CONVERTER}" "${REPLAY}" "${USER_DATA}/Replays/${NAME}" > /dev/null 2>&1 \
    || cp "${REPLAY}" "${USER_DATA}/Replays/${NAME}"

start=$(date +%s)
( cd "${APP}/Contents/MacOS" && \
  CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
  ./run.sh -headless -replay "${USER_DATA}/Replays/${NAME}" -replayTrace "${OUT}" -replayTraceTerrain 100 "$@" ) > "${LOG}" 2>&1
code=$?
secs=$(( $(date +%s) - start ))
compares=$(grep -a -c "REPLAY_CRC_COMPARE" "${LOG}")
mismatches=$(grep -a -c "REPLAY_CRC_COMPARE.* MISMATCH" "${LOG}")
if [[ ! -s "${OUT}" ]]; then
    echo "no trace written (exit ${code}, ${secs}s); log: ${LOG}" >&2
    exit $(( code == 0 ? 1 : code ))
fi
echo "trace ${OUT}: $(wc -c < "${OUT}" | tr -d ' ') bytes, ${secs}s, exit ${code}, ${compares} CRC compares, ${mismatches} mismatched; log: ${LOG}"
grep -a "\[ReplayTrace\]" "${LOG}" | tail -2
exit "${code}"
