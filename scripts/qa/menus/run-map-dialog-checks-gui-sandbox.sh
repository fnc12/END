#!/usr/bin/env bash
# The map dialog checks (run-map-dialog-checks-macos.sh) in the gui-sandbox Tart VM: the game takes the screen, so it
# runs there, never on the Mac's own desktop. Copies the app and the script into the VM over ssh, runs the checks at
# each size and copies the logs and the game's screenshots back.
#
#   ./scripts/qa/menus/run-map-dialog-checks-gui-sandbox.sh <END.app or GeneralsXZH.app with EndMaps.big> <out dir> ["W H" ...]
#
# Default sizes: "1920 1080" and "2560 1440"; the VM's display must be at least as big (tart set gui-sandbox --display
# 2560x1440 while it is stopped). The VM must be running (tart run gui-sandbox --no-graphics --no-audio) with Zero Hour's data in
# ~/GeneralsX/GeneralsZH. Exit code: the failed checks of all sizes.
# MENU_CHECKS picks another check script of this folder with the same arguments (default run-map-dialog-checks-macos.sh;
# run-mouse-side-button-checks-macos.sh: the side mouse buttons), or a path from this folder to a check script elsewhere
# (../maps/run-road-draw-checks-macos.sh: the roads drawn wherever the camera is).
# MENU_CHECKS_DATA=<folder> is copied into the VM too, and the check script finds it there in MENU_CHECKS_DATA (the build
# queue checks' map: run-build-queue-checks-macos.sh).
# MENU_CHECKS_ENV="NAME=value ..." sets those variables for the check script in the VM (a check script's options, as
# KILL_FRAME=200 of run-corridors-shop-window-checks-macos.sh).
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
REMOTE="${MENU_CHECKS_REMOTE:-menu-checks}"  # another folder in the VM for checks that run next to others
mkdir -p "${OUT}"

"${SSH[@]}" "rm -rf ~/${REMOTE} && mkdir -p ~/${REMOTE}/app" || exit 100
tar czf - -C "$(dirname "${APP}")" "$(basename "${APP}")" | "${SSH[@]}" "tar xzf - -C ~/${REMOTE}/app" || exit 100
scp -q "$(dirname "${BASH_SOURCE[0]}")/${CHECKS}" "admin@${IP}:${REMOTE}/" || exit 100
CHECKS="$(basename "${CHECKS}")"
DATA_ENV=""
if [[ -n "${MENU_CHECKS_DATA:-}" ]]; then
    "${SSH[@]}" "mkdir -p ~/${REMOTE}/data" || exit 100
    tar czf - -C "${MENU_CHECKS_DATA}" . | "${SSH[@]}" "tar xzf - -C ~/${REMOTE}/data" || exit 100
    DATA_ENV="MENU_CHECKS_DATA=\${HOME}/${REMOTE}/data"
fi

fail=0
for size in "${SIZES[@]}"; do
    read -r width height <<<"${size}"
    echo "== ${width}x${height}"
    "${SSH[@]}" "cd ~/${REMOTE} && ${DATA_ENV} ${MENU_CHECKS_ENV:-} ./${CHECKS} ~/${REMOTE}/app/$(basename "${APP}") ~/${REMOTE}/out-${width}x${height} ${width} ${height}"
    fail=$((fail + $?))
    scp -q -r "admin@${IP}:${REMOTE}/out-${width}x${height}" "${OUT}/"
done
"${SSH[@]}" "rm -rf ~/${REMOTE}"
echo "Failed checks, all sizes: ${fail}"
exit "${fail}"
