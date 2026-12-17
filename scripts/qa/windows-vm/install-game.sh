#!/usr/bin/env bash
# Put the newest Windows build of the game (Zero Hour, x86, from GitHub CI) into the Parallels VM
# "Windows 11 (2)" at C:\endgame, so the game can be run on Windows without the gaming PC.
#
#   ./scripts/qa/windows-vm/install-game.sh [run id]
#
# Without a run id: the newest run of "GeneralsX CI" on fnc12/END that still has the artifact
# windows-x86-GeneralsXZH.zip (Build Windows runs only when engine code changed, so that build is
# the engine of dev when no later engine change exists; END_BRANCH=master for the latest release's). C:\endgame\BUILD.txt names the commit.
# The game data is not copied: run-test-map.sh reads it from the Mac through the shared folder.
# The VM is resumed if needed and left running (suspend it with `prlctl suspend "Windows 11 (2)"`).
set -euo pipefail

VM="${WINDOWS_VM:-Windows 11 (2)}"
REPO="fnc12/END"
ARTIFACT="windows-x86-GeneralsXZH.zip"
RUN="${1:-}"

if [[ -z "${RUN}" ]]; then
    for id in $(gh run list -R "${REPO}" -w "GeneralsX CI" -b "${END_BRANCH:-dev}" -L 40 --json databaseId -q '.[].databaseId'); do
        if gh api "repos/${REPO}/actions/runs/${id}/artifacts" -q '.artifacts[] | select(.expired == false) | .name' \
            | grep -qx "${ARTIFACT}"; then
            RUN="${id}"
            break
        fi
    done
fi
[[ -n "${RUN}" ]] || { echo "no run of GeneralsX CI with ${ARTIFACT}" >&2; exit 1; }
SHA="$(gh run view "${RUN}" -R "${REPO}" --json headSha -q .headSha)"
echo "run ${RUN}, commit ${SHA}"

# The VM sees the Mac's home as \\Mac\Home; the scratch folder must be under it.
STAGE="$(mktemp -d "${HOME}/.end-windows-game.XXXXXX")"
trap 'rm -rf "${STAGE}"' EXIT
gh run download "${RUN}" -R "${REPO}" -n "${ARTIFACT}" -D "${STAGE}/game"
printf 'run %s\ncommit %s\n' "${RUN}" "${SHA}" > "${STAGE}/game/BUILD.txt"

prlctl list -o status "${VM}" | grep -q running || prlctl resume "${VM}" || prlctl start "${VM}"
source_share="\\\\Mac\\Home\\${STAGE#"${HOME}/"}\\game"
prlctl exec "${VM}" powershell -NoProfile -Command \
    "if (Test-Path C:\\endgame) { Remove-Item C:\\endgame -Recurse -Force }; \
     robocopy '${source_share}' C:\\endgame /E /NFL /NDL /NJH /NJS /NP | Out-Null; \
     if (-not (Test-Path C:\\endgame\\END.exe)) { exit 1 }; Get-Content C:\\endgame\\BUILD.txt"
