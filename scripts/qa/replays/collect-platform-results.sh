#!/usr/bin/env bash
# GeneralsX @build fnc12 11/12/2026 One platform's results of the replay and campaign tests, for the cross-platform
# comparison (compare-platform-results.sh): what GitHub's replay jobs uploaded as replay-results-<platform>, now made by
# END's own CI (.woodpecker/). Only the compared values leave the game logs: each replay's logic CRCs (frame + CRC),
# its name key table summary lines, the campaign missions' CRCs; never a game log or a game file.
#
#   ./scripts/qa/replays/collect-platform-results.sh <out folder>
#
# Reads logs/replay-tests/ and logs/campaign-tests/ of this checkout. The out folder is emptied first.
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
OUT="${1:?usage: collect-platform-results.sh <out folder>}"
rm -rf "${OUT}" && mkdir -p "${OUT}/campaign"
shopt -s nullglob
for crc in "${PROJECT_ROOT}"/logs/replay-tests/*.crc; do
    cp "${crc}" "${OUT}/"
done
for log in "${PROJECT_ROOT}"/logs/replay-tests/*.log; do
    # Only the name key summary line, never the game log itself.
    grep -a -o "NAMEKEY_TABLE.*" "${log}" > "${OUT}/$(basename "${log%.log}").namekeys" || true
done
[[ -f "${PROJECT_ROOT}/logs/campaign-tests/crc.txt" ]] && cp "${PROJECT_ROOT}/logs/campaign-tests/crc.txt" "${OUT}/campaign/"
echo "collected $(ls "${OUT}"/*.crc 2>/dev/null | wc -l | tr -d ' ') replays' CRCs into ${OUT}"
