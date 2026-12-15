#!/usr/bin/env bash
# The map dialog checks (run-map-dialog-checks-macos.sh) in the gui-sandbox Tart VM: the game takes the screen, so it
# runs there, never on the Mac's own desktop. Copies the app and the script into the VM over ssh, runs the checks at
# each size and copies the logs and the game's screenshots back.
#
#   ./scripts/qa/menus/run-map-dialog-checks-gui-sandbox.sh <END.app or GeneralsXZH.app with EndMaps.big> <out dir> ["W H" ...]
#
# Default sizes: "1920 1080" and "2560 1440"; the VM's display must be at least as big (tart set gui-sandbox --display
# 2560x1440 while it is stopped). The VM must be running (tart run gui-sandbox --no-graphics) with Zero Hour's data in
# ~/GeneralsX/GeneralsZH. Exit code: the failed checks of all sizes.
# MENU_CHECKS picks another check script of this folder with the same arguments (default run-map-dialog-checks-macos.sh;
# run-mouse-side-button-checks-macos.sh: the side mouse buttons).
set -uo pipefail

APP="${1:?usage: run-map-dialog-checks-gui-sandbox.sh <app> <out dir> [\"W H\" ...]}"
OUT="${2:?usage: run-map-dialog-checks-gui-sandbox.sh <app> <out dir> [\"W H\" ...]}"
shift 2
SIZES=("$@")
(( ${#SIZES[@]} > 0 )) || SIZES=("1920 1080" "2560 1440")
VM="${GUI_SANDBOX_VM:-gui-sandbox}"
IP="$(tart ip "${VM}" --resolver arp)" || { echo "the VM ${VM} is not running" >&2; exit 100; }
SSH=(ssh -o BatchMode=yes -o ConnectTimeout=10 "admin@${IP}")
CHECKS="${MENU_CHECKS:-run-map-dialog-checks-macos.sh}"
REMOTE="menu-checks"
mkdir -p "${OUT}"

"${SSH[@]}" "rm -rf ~/${REMOTE} && mkdir -p ~/${REMOTE}/app" || exit 100
tar czf - -C "$(dirname "${APP}")" "$(basename "${APP}")" | "${SSH[@]}" "tar xzf - -C ~/${REMOTE}/app" || exit 100
scp -q "$(dirname "${BASH_SOURCE[0]}")/${CHECKS}" "admin@${IP}:${REMOTE}/" || exit 100

fail=0
for size in "${SIZES[@]}"; do
    read -r width height <<<"${size}"
    echo "== ${width}x${height}"
    "${SSH[@]}" "cd ~/${REMOTE} && ./${CHECKS} ~/${REMOTE}/app/$(basename "${APP}") ~/${REMOTE}/out-${width}x${height} ${width} ${height}"
    fail=$((fail + $?))
    scp -q -r "admin@${IP}:${REMOTE}/out-${width}x${height}" "${OUT}/"
done
"${SSH[@]}" "rm -rf ~/${REMOTE}"
echo "Failed checks, all sizes: ${fail}"
exit "${fail}"
