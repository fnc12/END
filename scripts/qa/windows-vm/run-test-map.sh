#!/usr/bin/env bash
# Run a map headless in the Windows game inside the Parallels VM "Windows 11 (2)" and print its
# TEST_MAP lines, to compare them (logic_crc, cell) with a macOS or Linux run of the same map.
# Install the game first: ./scripts/qa/windows-vm/install-game.sh
#
#   ./scripts/qa/windows-vm/run-test-map.sh <map.endmap> [game arguments...]
#   e.g. run-test-map.sh logs/editor-heights/EditorHeights.endmap -testMapFrames 300 -testMapSeed 1 \
#            -testMapAI 3 -testMapCells "575,300;605,300"
#
# The map must be under the Mac's home folder (the VM reads it through \\Mac\Home). Game data:
# ~/GeneralsX/steam on the Mac (CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH as the VM sees them).
# The run uses a fresh user data folder C:\endtest\user; the whole log stays in C:\endtest\game.log.
# Exit code: the game's (124 on the timeout, PLAY_TIMEOUT seconds, default 600).
set -euo pipefail

VM="${WINDOWS_VM:-Windows 11 (2)}"
MAP="$(cd "$(dirname "$1")" && pwd -P)/$(basename "$1")"
shift
[[ "${MAP}" == "${HOME}/"* ]] || { echo "the map must be under ${HOME}" >&2; exit 100; }
NAME="$(basename "${MAP}" .endmap)"
TIMEOUT="${PLAY_TIMEOUT:-600}"
to_share() {  # a path under the Mac's home -> \\Mac\Home\...
    printf '\\\\Mac\\Home\\%s' "$(tr '/' '\\' <<<"${1#"${HOME}/"}")"
}
SCRIPT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)/run-test-map.ps1"
[[ "${SCRIPT}" == "${HOME}/"* ]] || { echo "the repo must be under ${HOME}" >&2; exit 100; }

prlctl list -o status "${VM}" | grep -q running || prlctl resume "${VM}" || prlctl start "${VM}"
# Game arguments are joined with spaces: an argument must not contain a space.
prlctl exec "${VM}" powershell -NoProfile -ExecutionPolicy Bypass -File "$(to_share "${SCRIPT}")" \
    -Map "$(to_share "${MAP}")" -GameArgs "$*" -TimeoutSeconds "${TIMEOUT}" | iconv -f cp866 -t utf-8
