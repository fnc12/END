#!/usr/bin/env bash
# The Linux editor's checks in its real window, without a display or a desktop (a headless X server, Xvfb, with Mesa's
# software OpenGL), on the Hormuz map made from nothing with the editor core's agent commands
# (scripts/qa/maps/hormuz/build_hormuz_map.py) and this machine's game data (nothing of the game is written here):
# - `end-editor --ui-check`: the window driven as a user does (src/views/ui_check.cpp), into <out dir>/ui-check.txt;
# - screenshots of the whole window, light and dark: the system's color scheme set through GNOME's setting (the
#   editor follows it like on a desktop), <out dir>/linux-light.png and linux-dark.png, the shape website/editor_shots.py
#   takes.
#
#   Editor/linux/run-ui-checks.sh <build dir> <Zero Hour data> <Generals data> <out dir>
#
# Exit code 0 when every UI check passed and both screenshots are written.
set -euo pipefail

BUILD="$(cd "${1:?usage: run-ui-checks.sh <build dir> <zh> <generals> <out dir>}" && pwd)"
ZH="${2:?Zero Hour data}"
GENERALS="${3:?Generals data}"
OUT="${4:?out dir}"
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd)"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

WORK="$(mktemp -d)"
cleanup() {
    [[ -n "${XVFB_PID:-}" ]] && kill "${XVFB_PID}" 2>/dev/null || true
    rm -rf "${WORK}"
}
trap cleanup EXIT

python3 -I "${ROOT}/scripts/qa/maps/hormuz/build_hormuz_map.py" "${BUILD}/core/end-editor-cli" "${ZH}" "${GENERALS}" "${WORK}/maps" \
    > "${WORK}/hormuz.log" 2>&1 || { tail -30 "${WORK}/hormuz.log"; exit 1; }
MAP="${WORK}/maps/Straight to Hormuz/Straight to Hormuz.endmap"
[[ -s "${MAP}" ]] || { echo "the Hormuz map was not made" >&2; exit 1; }

DISPLAY_NUMBER=97
Xvfb ":${DISPLAY_NUMBER}" -screen 0 2600x1800x24 -nolisten tcp > "${WORK}/xvfb.log" 2>&1 &
XVFB_PID=$!
for _ in $(seq 50); do
    [[ -e "/tmp/.X11-unix/X${DISPLAY_NUMBER}" ]] && break
    sleep 0.1
done

export DISPLAY=":${DISPLAY_NUMBER}" GDK_BACKEND=x11 LIBGL_ALWAYS_SOFTWARE=1 NO_AT_BRIDGE=1
export GSETTINGS_BACKEND=keyfile XDG_CONFIG_HOME="${WORK}/config" XDG_DATA_HOME="${WORK}/data" XDG_CACHE_HOME="${WORK}/cache"
unset DBUS_SESSION_BUS_ADDRESS
failed=0
"${BUILD}/end-editor" --ui-check "${ZH}" "${GENERALS}" "${MAP}" "${OUT}/ui-check.txt" > "${WORK}/ui-check.log" 2>&1 || failed=$?
cat "${OUT}/ui-check.txt"
for scheme in light dark; do
    gsettings set org.gnome.desktop.interface color-scheme "prefer-${scheme}"
    # The website's pictures (website/editor_shots.py): 1024 x 681 points like the macOS and Windows shots, at twice
    # the scale (2048 x 1362 pixels); --size is the window with its 10 points of client-side decoration.
    GDK_SCALE=2 "${BUILD}/end-editor" --screenshot "${ZH}" "${GENERALS}" "${MAP}" "${OUT}/linux-${scheme}.png" --size 1034x691
done
ls -l "${OUT}"/linux-light.png "${OUT}"/linux-dark.png
exit "${failed}"
