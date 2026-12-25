#!/usr/bin/env bash
# The main menu's faction emblem checks (run-main-menu-logo-checks-macos.sh) in the gui-sandbox Tart VM: the game takes
# the screen, so it runs there, never on the Mac's own desktop. Copies the app and the scripts into the VM over ssh,
# runs the checks at each size and copies the logs and the game's screenshots back.
#
#   ./scripts/qa/menus/run-main-menu-logo-checks-gui-sandbox.sh <END.app or GeneralsXZH.app> <out dir> ["W H" ...]
#
# Default size: "1920 1080"; the VM's display must be at least as big. The VM must be running (on this Mac: hq-vm lease)
# with Zero Hour's data in ~/GeneralsX/GeneralsZH. Exit code: the failed checks of all sizes.
set -uo pipefail

APP="${1:?usage: run-main-menu-logo-checks-gui-sandbox.sh <app> <out dir> [\"W H\" ...]}"
OUT="${2:?usage: run-main-menu-logo-checks-gui-sandbox.sh <app> <out dir> [\"W H\" ...]}"
shift 2
SIZES=("$@")
(( ${#SIZES[@]} > 0 )) || SIZES=("1920 1080")
VM="${GUI_SANDBOX_VM:-gui-sandbox}"
IP="$(tart ip "${VM}" --resolver arp)" || { echo "the VM ${VM} is not running" >&2; exit 100; }
SSH=(ssh -o BatchMode=yes -o ConnectTimeout=10 "admin@${IP}")
REMOTE="main-menu-logo-checks"
SCRIPTS="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
mkdir -p "${OUT}"

"${SSH[@]}" "rm -rf ~/${REMOTE} && mkdir -p ~/${REMOTE}/app ~/${REMOTE}/scripts/qa/menus ~/${REMOTE}/scripts/ci" || exit 100
tar czf - -C "$(dirname "${APP}")" "$(basename "${APP}")" | "${SSH[@]}" "tar xzf - -C ~/${REMOTE}/app" || exit 100
scp -q "${SCRIPTS}/qa/menus/run-main-menu-logo-checks-macos.sh" "admin@${IP}:${REMOTE}/scripts/qa/menus/" || exit 100
scp -q "${SCRIPTS}/ci/run-with-timeout.sh" "admin@${IP}:${REMOTE}/scripts/ci/" || exit 100

fail=0
for size in "${SIZES[@]}"; do
    read -r width height <<<"${size}"
    echo "== ${width}x${height}"
    "${SSH[@]}" "cd ~/${REMOTE} && ./scripts/qa/menus/run-main-menu-logo-checks-macos.sh ~/${REMOTE}/app/$(basename "${APP}") ~/${REMOTE}/out-${width}x${height} ${width} ${height}"
    fail=$((fail + $?))
    scp -q -r "admin@${IP}:${REMOTE}/out-${width}x${height}" "${OUT}/"
done
"${SSH[@]}" "rm -rf ~/${REMOTE}"
echo "Failed checks, all sizes: ${fail}"
exit "${fail}"
