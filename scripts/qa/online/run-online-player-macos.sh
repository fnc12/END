#!/usr/bin/env bash
# One headless player of an online game through an END relay server, on macOS (Common/LanTest.h with
# -onlineServer): for mixed-platform games (a Linux, Windows or macOS host elsewhere) and local checks.
# A throwaway profile (HOME redirected), -noaudio, low priority.
#
#   ./scripts/qa/online/run-online-player-macos.sh <GeneralsXZH.app> <ws://server:port/relay> host|join <name> [maps folder] [-- game args]
#
# The host needs a maps folder holding the map (LAN_MAP, default "straight to hormuz.endmap"); a joiner receives it.
# Environment: LAN_PLAYERS, LAN_AI, LAN_SLOTS, LAN_FRAMES (default 1800), LAN_SEED, LAN_CRC_INTERVAL, LAN_BOT=1,
# LAN_TIMEOUT (seconds, default 1200). The LAN_TEST lines go to stdout; the exit code is the game's.
set -uo pipefail
RUN_WITH_TIMEOUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../ci" && pwd)/run-with-timeout.sh"  # the game run with a time limit
[[ $# -ge 4 ]] || { echo "usage: $0 <GeneralsXZH.app> <ws://server:port/relay> host|join <name> [maps folder] [-- args]" >&2; exit 100; }
APP="$(cd "$1" && pwd)"; SERVER="$2"; ROLE="$3"; NAME="$4"; shift 4
MAPS=""
if [[ $# -gt 0 && "$1" != "--" ]]; then MAPS="$(cd "$1" && pwd)"; shift; fi
[[ $# -gt 0 && "$1" == "--" ]] && shift
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || exit 100
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || exit 100
PROFILE="$(mktemp -d "${TMPDIR:-/tmp}/end-online-${NAME}-XXXXXX")"
trap 'rm -rf "${PROFILE}"' EXIT
USER_DATA="${PROFILE}/Library/Application Support/GeneralsX/GeneralsZH"
mkdir -p "${USER_DATA}/Maps"
[[ -n "${MAPS}" ]] && cp -R "${MAPS}/." "${USER_DATA}/Maps/"
args=(-headless -noaudio -onlineServer "${SERVER}" -lanTest "${ROLE}" -lanTestName "${NAME}"
      -lanTestFrames "${LAN_FRAMES:-1800}" -lanTestCRCInterval "${LAN_CRC_INTERVAL:-100}" -lanTestTimeout 300)
if [[ "${ROLE}" == host ]]; then
    args+=(-lanTestMap "${LAN_MAP:-straight to hormuz.endmap}" -lanTestPlayers "${LAN_PLAYERS:-2}" -lanTestSeed "${LAN_SEED:-1}")
    [[ -n "${LAN_AI-}" ]] && args+=(-lanTestAI "${LAN_AI}")
    [[ -n "${LAN_SLOTS:-}" ]] && args+=(-lanTestSlots "${LAN_SLOTS}")
fi
[[ -n "${LAN_BOT:-}" ]] && args+=(-lanTestBot)
cd "${APP}/Contents/MacOS" || exit 100
CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${PROFILE}" \
    nice -n 19 "${RUN_WITH_TIMEOUT}" "${LAN_TIMEOUT:-1200}" ./run.sh "${args[@]}" "$@" 2>&1 | grep -a --line-buffered "^LAN_TEST\|TEST_MAP end_map"
exit "${PIPESTATUS[0]}"
