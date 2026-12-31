#!/usr/bin/env bash
# The skirmish map dialog's tabs for a player who updates END (the owner's bug of 30/12/2026, gaming PC): "Bay of Pigs"
# ships in EndMaps.big since 0.1.6, yet it was still listed under Unofficial Maps. It was the END Editor's Play test
# copy, <user data>/Maps/__EditorTest/__EditorTest.endmap, which holds the edited map with its own name.
#
#   ./scripts/qa/menus/run-map-dialog-test-copy-checks-macos.sh <END.app with EndMaps.big> <out dir> [width height]
#
# The user data folder is that of such a player: Options.ini with the dialog's last tab Unofficial Maps, the editor's
# test copy of Bay of Pigs (taken from the app's EndMaps.big), and a MapCache.ini of an older END that still lists a
# user copy of Bay of Pigs the player has removed since (Maps/Bay of Pigs/Bay of Pigs.endmap, isOfficial = no).
# Checked through the real menus with -shellClicks: the dialog opens on Unofficial Maps and lists no Bay of Pigs there;
# END Maps lists Bay of Pigs, Straight to Hormuz and Pripyat V3, once each. Screenshots of both tabs (the game's own)
# go to <out dir>. The game takes the screen: only on a machine nobody uses (the gui-sandbox VM:
# MENU_CHECKS=run-map-dialog-test-copy-checks-macos.sh run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1920 1080"),
# never on someone's desktop and never in the CI. Game data: CNC_GENERALS_ZH_PATH (default ~/GeneralsX/GeneralsZH).
# Exit code: the number of failed checks.
set -uo pipefail
# The game run with a time limit: scripts/ci/run-with-timeout.sh in the repository; a copy of this script alone (the
# gui-sandbox VM) has perl's alarm instead.
RUN_WITH_TIMEOUT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../ci" 2>/dev/null && pwd)/run-with-timeout.sh"
with_timeout() {  # with_timeout <seconds> <command> [arguments...]
    if [[ -x "${RUN_WITH_TIMEOUT}" ]]; then
        "${RUN_WITH_TIMEOUT}" "$@"
    else
        perl -e 'alarm shift; exec @ARGV or die "cannot run $ARGV[0]\n"' "$@"
    fi
}

APP="${1:?usage: run-map-dialog-test-copy-checks-macos.sh <app> <out dir> [width height]}"
OUT="${2:?usage: run-map-dialog-test-copy-checks-macos.sh <app> <out dir> [width height]}"
WIDTH="${3:-1920}"
HEIGHT="${4:-1080}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-180}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
[[ -x "${APP}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${APP}" >&2; exit 100; }
[[ -f "${APP}/Contents/Resources/EndMaps.big" ]] || { echo "no EndMaps.big in ${APP}" >&2; exit 100; }
mkdir -p "${OUT}"
OUT="$(cd "${OUT}" && pwd -P)"
WORK="$(mktemp -d)"
WORK="$(cd "${WORK}" && pwd -P)"
trap 'rm -rf "${WORK}"' EXIT
fail=0

USER_DATA="${WORK}/user"
mkdir -p "${USER_DATA}/Maps/__EditorTest"
printf 'Resolution = %s %s\nMapDialogTab = Unofficial\n' "${WIDTH}" "${HEIGHT}" > "${USER_DATA}/Options.ini"
# The editor's test copy: Bay of Pigs as EndMaps.big holds it; and the old MapCache.ini.
python3 -I - "${APP}/Contents/Resources/EndMaps.big" "${USER_DATA}" <<'PYTHON' || { echo "could not seed the user data" >&2; exit 100; }
import os, struct, sys
big_path, user_data = sys.argv[1], sys.argv[2]
data = open(big_path, "rb").read()
count = struct.unpack(">I", data[8:12])[0]
position = 16
for _ in range(count):
    offset, size = struct.unpack(">II", data[position:position + 8])
    end = data.index(b"\0", position + 8)
    name = data[position + 8:end].decode("latin1").replace("\\", "/")
    position = end + 1
    if name.lower() == "maps/bay of pigs/bay of pigs.endmap":
        with open(os.path.join(user_data, "Maps", "__EditorTest", "__EditorTest.endmap"), "wb") as copy:
            copy.write(data[offset:offset + size])
        break
else:
    sys.exit("EndMaps.big holds no Bay of Pigs")
removed_copy = (user_data.rstrip("/") + "/Maps/Bay of Pigs/Bay of Pigs.endmap").lower()
key = "".join(c if c.isalnum() and c.isascii() else "_%02X" % ord(c) for c in removed_copy)
starts = "".join("  Player_%d_Start = X:%d.00 Y:500.00 Z:0.00\n" % (i, 500 * i) for i in range(1, 7))
with open(os.path.join(user_data, "Maps", "MapCache.ini"), "w") as cache:
    cache.write("; written by an older END\n\nMapCache %s\n  fileSize = 4608000\n  fileCRC = 123456789\n"
                "  timestampLo = 0\n  timestampHi = 0\n  isOfficial = no\n  isMultiplayer = yes\n  numPlayers = 6\n"
                "  extentMin = X:0.00 Y:0.00 Z:0.00\n  extentMax = X:3500.00 Y:3500.00 Z:0.00\n"
                "  nameLookupTag = MAP:BayOfPigs\n%sEND\n" % (key, starts))
PYTHON

DIALOG="SkirmishMapSelectMenu.wnd"
SCREEN="SkirmishGameOptionsMenu.wnd"
OPEN="MainMenu.wnd:ButtonSinglePlayer,6;MainMenu.wnd:ButtonSkirmish,2;${SCREEN}:ButtonSelectMap,4"

state() {  # state <log> <window> [n]: the n-th (default 1st) SHELL_STATE line of that window
    grep -a "^SHELL_STATE window=$2 " "$1" | sed -n "${3:-1}p"
}

field() {  # field <line> <name>: a value of a SHELL_ line (quoted values without their quotes)
    sed -E -n "s/.* $2=('([^']*)'|([^ ]*)).*/\\2\\3/p" <<<"$1"
}

expect() {  # expect <description> <actual> <expected>
    if [[ "$2" == "$3" ]]; then
        echo "PASS  $1 ($2)"
    else
        echo "FAIL  $1 (got '$2', expected '$3')"
        fail=$((fail + 1))
    fi
}

count() {  # count <items> <item>: how often the item is in a list's items ('|' between them)
    tr '|' '\n' <<<"$1" | grep -c -x -F "$2"
}

clicks="${OPEN};@state:${DIALOG}:RadioButtonUserMaps,0.5;@state:${DIALOG}:ListboxMap,0;@screenshot,1"
clicks+=";@click:${DIALOG}:RadioButtonEndMaps,1;@state:${DIALOG}:RadioButtonEndMaps,0.5;@state:${DIALOG}:ListboxMap,0"
clicks+=";@screenshot,1;@key:escape,1;@quit,2"
CNC_GENERALS_ZH_PATH="${ZH_DATA}" GENERALSX_USER_DATA_DIR="${USER_DATA}" \
    with_timeout "${TIMEOUT_SECONDS}" "${APP}/Contents/MacOS/run.sh" -win -noaudio \
    -shellClicks "${clicks}" > "${OUT}/test-copy.log" 2>&1
index=0
while IFS= read -r shot; do
    index=$((index + 1))
    mv "${shot}" "${OUT}/map-dialog-test-copy-${WIDTH}x${HEIGHT}-${index}.png"
done < <(find "${USER_DATA}" -name '*sshot_*.png' | sort)
cp "${USER_DATA}/Maps/MapCache.ini" "${OUT}/MapCache-after.ini" 2>/dev/null

log="${OUT}/test-copy.log"
unofficial="$(state "${log}" "${DIALOG}:ListboxMap" 1)"
end_maps="$(state "${log}" "${DIALOG}:ListboxMap" 2)"
expect "the dialog opens on Unofficial Maps (the tab chosen last)" \
    "$(field "$(state "${log}" "${DIALOG}:RadioButtonUserMaps")" selected)" "1"
expect "Unofficial Maps lists no Bay of Pigs (the editor's test copy, the removed copy)" \
    "$(count "$(field "${unofficial}" items)" "Bay of Pigs (6)")" "0"
expect "END Maps is selected after the click" "$(field "$(state "${log}" "${DIALOG}:RadioButtonEndMaps")" selected)" "1"
for map in "Bay of Pigs (6)" "Straight to Hormuz (4)" "Pripyat V3 (2)"; do
    expect "END Maps lists ${map} once" "$(count "$(field "${end_maps}" items)" "${map}")" "1"
done
expect "the old MapCache.ini no longer lists the removed copy" \
    "$(grep -a -c -i "maps_2Fbay_20of_20pigs" "${OUT}/MapCache-after.ini")" "0"
expect "screenshots of both tabs" "${index}" "2"

echo "Failed checks: ${fail}"
exit "${fail}"
