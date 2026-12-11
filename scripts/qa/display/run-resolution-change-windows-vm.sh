#!/usr/bin/env bash
# A resolution change through OPTIONS in the Windows game inside the Parallels VM "Windows 11 (2)" (the game installed
# by scripts/qa/windows-vm/install-game.sh), checked: the new mode shows frames and the "keep this resolution?" dialog
# counts down; with no answer the old mode comes back by itself and Options.ini keeps the old resolution; with OK
# the new one stays. The VM's own screen is captured from outside (prlctl capture: what the monitor shows, black or
# not) at the new mode and after the answer; the game's screenshots are copied too.
#
#   ./scripts/qa/display/run-resolution-change-windows-vm.sh <out dir> <start "W H"> <target "W x H"> [timeout|ok] [windowed|fullscreen]
#
# <out dir> must be under the home folder (the VM reads it). Game data: ~/GeneralsX/steam on the Mac (as run-test-map.sh). Never on a machine someone is using: the game takes
# the VM's screen. Exit code: the number of failed checks.
set -uo pipefail

VM="${WINDOWS_VM:-Windows 11 (2)}"
OUT="$1"; START="$2"; TARGET="$3"; ANSWER="${4:-timeout}"; MODE="${5:-fullscreen}"
mkdir -p "${OUT}"
[[ "$(cd "${OUT}" && pwd -P)" == "${HOME}/"* ]] || { echo "the out dir must be under ${HOME} (the VM sees it as \\Mac\Home)" >&2; exit 100; }
OUT="$(cd "${OUT}" && pwd -P)"
# The VM reads the script through \\Mac\Home: a copy next to the results.
cp "$(dirname "${BASH_SOURCE[0]}")/run-resolution-change.ps1" "${OUT}/"
SHARE="\\\\Mac\\Home\\$(tr '/' '\\' <<<"${OUT#"${HOME}/"}")\\run-resolution-change.ps1"
prlctl list -o status "${VM}" | grep -q running || prlctl resume "${VM}" || prlctl start "${VM}"

# The VM's screen: in the new mode (accept at ~30 s after the shell starts) and after the answer.
( sleep 45; prlctl capture "${VM}" --file "${OUT}/vm-1-new-mode.png" >/dev/null 2>&1
  sleep 25; prlctl capture "${VM}" --file "${OUT}/vm-2-after-answer.png" >/dev/null 2>&1 ) &
capturer=$!
windowed=""
[[ "${MODE}" == windowed ]] && windowed="-Windowed"
prlctl exec "${VM}" --current-user powershell -NoProfile -ExecutionPolicy Bypass -File "${SHARE}" \
    -Start "'${START}'" -Target "'${TARGET}'" -Answer "${ANSWER}" -ExtraArgs "'${GAME_ARGS:-}'" -ExtraOptions "'${GAME_OPTIONS:-}'" -ExtraEnvironment "'${GAME_ENV:-}'" ${windowed} | iconv -f cp866 -t utf-8 | tr -d '\r' > "${OUT}/result.txt"
wait "${capturer}"
prlctl exec "${VM}" powershell -NoProfile -Command \
    "Copy-Item 'C:\\endres\\user\\Screenshots\\*.png' '\\\\Mac\\Home\\$(tr '/' '\\' <<<"${OUT#"${HOME}/"}")' -ErrorAction SilentlyContinue" >/dev/null 2>&1
cat "${OUT}/result.txt"

start_size="${START/ /x}"
target_size="${TARGET// x /x}"
displays=()
while IFS= read -r line; do displays+=("${line}"); done < <(grep '^SHELL_DISPLAY' "${OUT}/result.txt")
fail=0
field() {  # field <SHELL_DISPLAY line> <name>
    sed -E "s/.* $2=('[^']*'|[^ ]*).*/\\1/" <<<"$1"
}
size() { echo "$(field "$1" width)x$(field "$1" height)"; }
expect() {  # expect <description> <actual> <expected>
    if [[ "$2" == "$3" ]]; then echo "PASS  $1 ($2)"; else echo "FAIL  $1 (got '$2', expected '$3')"; fail=$((fail + 1)); fi
}
expect "the run ends by itself" "$(grep '^exit' "${OUT}/result.txt")" "exit 0"
expect "the target resolution is in the menu" "$(grep -c "entry='${TARGET}' found=yes" "${OUT}/result.txt")" "1"
expect "all display reports" "${#displays[@]}" "$( [[ ${ANSWER} == ok ]] && echo 4 || echo 5)"
if (( ${#displays[@]} >= 4 )); then
    expect "the game starts at ${start_size}" "$(size "${displays[0]}")" "${start_size}"
    expect "after OPTIONS: ${target_size}" "$(size "${displays[1]}")" "${target_size}"
    presented="$(field "${displays[1]}" presented)"
    expect "the new mode presents frames" "$(( presented > 30 ))" "1"
    expect "no refused presents in the new mode" "$(field "${displays[1]}" failed)" "0"
    expect "the dialog counts down" "$(grep -c "seconds" <<<"$(field "${displays[1]}" message)")" "1"
    last="${displays[${#displays[@]}-1]}"
    if [[ "${ANSWER}" == ok ]]; then
        expect "after OK the new mode stays" "$(size "${last}")" "${target_size}"
        expect "Options.ini keeps the new resolution" "$(grep '^options:' "${OUT}/result.txt" | tr -s ' ')" "options: Resolution = ${TARGET// x / }"
    else
        expect "without an answer the old mode comes back" "$(size "${last}")" "${start_size}"
        expect "Options.ini keeps the old resolution" "$(grep '^options:' "${OUT}/result.txt" | tr -s ' ')" "options: Resolution = ${START}"
    fi
    expect "the dialog is gone" "$(field "${last}" message)" "''"
    presented="$(field "${last}" presented)"
    expect "frames are presented at the end" "$(( presented > 0 ))" "1"
fi
echo "failed checks: ${fail}"
exit "${fail}"
