#!/usr/bin/env bash
# Headless test (macOS): a save game of an older END build goes on in a newer one whose trigger compiler or virtual
# machine changed (END-TRIGGERS-DESIGN.md 9.8, etg::ProcessMapper).
#
# The owner's playtest of 08/12/2026: his save of "Straight to Hormuz" made by 46bf5c1bb (trigger virtual machine
# version 3) did not load in b1ea4b2fb (version 4): "[EndTriggers] ERROR the save game's END trigger program ... is not
# the map's ...". A save carries its own trigger set (the map it embeds); the build that loads it compiles that set
# again, and when the program differs only because the compiler did, the state is restored by name.
#
# Usage:
#   ./scripts/qa/maps/run-end-trigger-save-migration-tests-macos.sh <new END.app> <old END.app> [end-editor-cli] [old commit]
#
# <old END.app> is a build of [old commit] (default 46bf5c1bb, the owner's save's build: virtual machine version 3,
# END triggers save version 2). The map is the Hormuz test copy of that commit (its hormuz.etg and tension-test.json,
# taken with git archive, built with end-editor-cli): at 2 s four ships, the shipyard and a Patriot of the local player
# die at the shore, TensionPoints 140, TensionLevel 1.
#   1. OldBuild: the old build plays it, saves at frame 120 (TestMapSaveLoad.sav), loads it and goes on to frame 450.
#   2. Migrated: the new build plays the same map to frame 120, loads the old build's save instead of saving
#      (-testMapLoadFile) and goes on to frame 450: the save loads with the same logic CRC, the log says the program
#      was recompiled, and at frame 450 the logic CRC, TensionPoints, TensionLevel and every trigger's state are the
#      old build's.
#   3. NewSave: the new build saves at frame 120 itself (its own END triggers save version) and loads it: same CRC.
#   4. Unmapped: that save with the variable TensionPoints renamed in its END triggers chunk: the load is refused with
#      the player's message and the reason in the log.
#   5. Unknown: that save with a field this build does not know (the variable's "type" renamed "tone"; END triggers
#      save version 4): refused with the player's message about unknown END trigger data, the field named in the log.
#   6. Newer: that save with its END triggers chunk's version raised above this build's: refused with the player's
#      message that a newer END made it (not the generic load error).
# When the old commit's trigger virtual machine is this build's, the old save's program is the same one and the check
# that the log says "compiled by another build" is skipped (an old build of the same virtual machine, such as the
# installed END.app: its save is only an older save version).
# Logs: logs/end-trigger-save-migration/. Exit code: number of failed checks.
#
# Environment: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals),
# PLAY_TIMEOUT seconds per run (default 600).
set -uo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
APP="${1:?usage: run-end-trigger-save-migration-tests-macos.sh <new END.app> <old END.app> [end-editor-cli] [old commit]}"
OLD_APP="${2:?usage: run-end-trigger-save-migration-tests-macos.sh <new END.app> <old END.app> [end-editor-cli] [old commit]}"
CLI="${3:-${PROJECT_ROOT}/build/editor-core/end-editor-cli}"
OLD_COMMIT="${4:-46bf5c1bb}"
TIMEOUT_SECONDS="${PLAY_TIMEOUT:-600}"
LOG_DIR="${PROJECT_ROOT}/logs/end-trigger-save-migration"
NAME="Straight to Hormuz"
SAVE_FRAME=120
FRAMES=450

ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
for app in "${APP}" "${OLD_APP}"; do
    [[ -x "${app}/Contents/MacOS/run.sh" ]] || { echo "not an END app: ${app}" >&2; exit 100; }
done
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
mkdir -p "${LOG_DIR}"
rm -f "${LOG_DIR}"/*.log

fail=0
pass() { echo "PASS  $1"; }
failed() { echo "FAIL  $1"; fail=$((fail + 1)); }
check() {  # description, condition (0 = true)
    if [[ "$2" == 0 ]]; then pass "$1"; else failed "$1"; fi
}
has() {  # log, extended regular expression
    grep -a -q -E "$2" "$1"
}

# The old commit's map scripts (its trigger set and test scripts) and the script table they read (Scripts.h), built
# with the editor's agent commands.
OLD_SCRIPTS="${WORK}/old-scripts"
mkdir -p "${OLD_SCRIPTS}"
git -C "${PROJECT_ROOT}" archive "${OLD_COMMIT}" scripts/qa/maps GeneralsMD/Code/GameEngine/Include/GameLogic/Scripts.h \
    | tar -x -C "${OLD_SCRIPTS}" || { echo "cannot take scripts/qa/maps of ${OLD_COMMIT}" >&2; exit 100; }
HERE="${OLD_SCRIPTS}/scripts/qa/maps/hormuz"
python3 -I "${HERE}/build_hormuz_map.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${WORK}/maps" "${HERE}/tension-test.json" \
    > "${LOG_DIR}/build.log" 2>&1
built=$?
check "the Hormuz test copy of ${OLD_COMMIT} made with the editor" "$([[ "${built}" == 0 && -f "${WORK}/maps/${NAME}/${NAME}.endmap" ]]; echo $?)"
[[ "${built}" == 0 ]] || { tail -20 "${LOG_DIR}/build.log"; exit "${fail}"; }

profile() {  # name: a throwaway HOME with the map in its user Maps folder
    local home="${WORK}/$1"
    mkdir -p "${home}/Library/Application Support/GeneralsX/GeneralsZH/Maps/HormuzSave" \
             "${home}/Library/Application Support/GeneralsX/GeneralsZH/Save"
    cp "${WORK}/maps/${NAME}/${NAME}.endmap" "${home}/Library/Application Support/GeneralsX/GeneralsZH/Maps/HormuzSave/HormuzSave.endmap"
    echo "${home}"
}
save_folder() { echo "$1/Library/Application Support/GeneralsX/GeneralsZH/Save"; }

play() {  # name, app, home, extra arguments...
    local name="$1" app="$2" home="$3"
    shift 3
    ( cd "${app}/Contents/MacOS" && \
      CNC_GENERALS_ZH_PATH="${ZH_DATA}" CNC_GENERALS_PATH="${GEN_DATA}" HOME="${home}" \
      "${PROJECT_ROOT}/scripts/ci/run-with-timeout.sh" "${TIMEOUT_SECONDS}" ./run.sh -headless -noaudio \
          -testMap "${home}/Library/Application Support/GeneralsX/GeneralsZH/Maps/HormuzSave/HormuzSave.endmap" \
          -testMapFrames "${FRAMES}" -testMapSeed 1 -testMapFaction FactionAmerica -testMapStart 1 -testMapAI 1 \
          -testMapSaveFrame "${SAVE_FRAME}" "$@" ) > "${LOG_DIR}/${name}.log" 2>&1
    echo "exit $?" >> "${LOG_DIR}/${name}.log"
    grep -a -E "^TEST_MAP (ok|error|save_load|logic_crc|trigger|trigger_variable) |^\[EndTriggers\]|^Cannot load" "${LOG_DIR}/${name}.log" \
        | sed "s/^/  ${name}: /"
}

# The state at the end of a run: the variables and every trigger's state, as TEST_MAP lines.
final_state() {
    grep -a -E "^TEST_MAP (trigger_variable|trigger) " "$1" | sed -E 's/ failed_frame=[0-9]+//'
}

# 1. The old build saves (virtual machine version 3, save version 2), loads its own save and goes on.
OLD_HOME="$(profile old)"
play OldBuild "${OLD_APP}" "${OLD_HOME}"
OLD_LOG="${LOG_DIR}/OldBuild.log"
old_saved_crc="$(grep -a -E -o "^TEST_MAP save_load frame=${SAVE_FRAME} loaded_frame=${SAVE_FRAME} crc_before=[0-9A-F]{8}" "${OLD_LOG}" | sed 's/.*crc_before=//')"
old_crc="$(grep -a -E -o "^TEST_MAP logic_crc frame=${FRAMES} crc=[0-9A-F]{8}" "${OLD_LOG}" | sed 's/.*crc=//')"
check "OldBuild: the old build saved at frame ${SAVE_FRAME} (CRC ${old_saved_crc:-none}) and went on to frame ${FRAMES} (CRC ${old_crc:-none})" \
    "$([[ -n "${old_saved_crc}" && -n "${old_crc}" && -f "$(save_folder "${OLD_HOME}")/TestMapSaveLoad.sav" ]]; echo $?)"
if [[ "${OLD_COMMIT}" == 46bf5c1bb ]]; then
    check "OldBuild: the map has the old trigger set (6 triggers, no \"First shot\")" \
        "$(has "${OLD_LOG}" '^TEST_MAP end_triggers active=yes triggers=6 '; echo $?)"
fi
check "OldBuild: the shore deaths raised the tension (level 1) and it stays up at frame ${FRAMES}" \
    "$(has "${OLD_LOG}" '^TEST_MAP trigger_variable name=TensionLevel value=1$'; echo $?)"

# 2. The new build loads the old build's save and goes on as the old build did.
NEW_HOME="$(profile new)"
cp "$(save_folder "${OLD_HOME}")/TestMapSaveLoad.sav" "$(save_folder "${NEW_HOME}")/OldBuild.sav"
play Migrated "${APP}" "${NEW_HOME}" -testMapLoadFile OldBuild.sav
NEW_LOG="${LOG_DIR}/Migrated.log"
check "Migrated: the old save loads, with the old build's logic CRC (${old_saved_crc:-none})" \
    "$(has "${NEW_LOG}" "^TEST_MAP save_load frame=${SAVE_FRAME} loaded_frame=${SAVE_FRAME} crc_before=${old_saved_crc:-none} crc_after=${old_saved_crc:-none} file='OldBuild.sav'"; echo $?)"
vm_version() {  # a commit ("" for the working tree): its trigger virtual machine version
    local header="Core/Libraries/Source/EndTriggers/include/end_triggers/virtual_machine_version.h"
    if [[ -n "$1" ]]; then git -C "${PROJECT_ROOT}" show "$1:${header}"; else cat "${PROJECT_ROOT}/${header}"; fi \
        | grep -E -o 'virtualMachineVersion = [0-9]+' | grep -E -o '[0-9]+$'
}
if [[ "$(vm_version "${OLD_COMMIT}")" != "$(vm_version "")" ]]; then
    check "Migrated: the log says the trigger set was compiled again and its state restored by name" \
        "$(has "${NEW_LOG}" "^\[EndTriggers\] the save game's END trigger program [0-9a-f]{64} was compiled by another build; .* \(END triggers save version [0-9]+\)$"; echo $?)"
fi
check "Migrated: the game goes on to frame ${FRAMES} as the old build's did (CRC ${old_crc:-none})" \
    "$(has "${NEW_LOG}" "^TEST_MAP logic_crc frame=${FRAMES} crc=${old_crc:-none}$"; echo $?)"
check "Migrated: TensionPoints, TensionLevel and every trigger's state at frame ${FRAMES} are the old build's" \
    "$([[ -n "$(final_state "${OLD_LOG}")" && "$(final_state "${OLD_LOG}")" == "$(final_state "${NEW_LOG}")" ]]; echo $?)"
final_state "${NEW_LOG}" | sed 's/^/  Migrated final: /'

# 3. The new build's own save loads with the same CRC.
SAVE_HOME="$(profile newsave)"
play NewSave "${APP}" "${SAVE_HOME}"
SAVE_LOG="${LOG_DIR}/NewSave.log"
check "NewSave: the new build's save loads with the same logic CRC" \
    "$(has "${SAVE_LOG}" "^TEST_MAP save_load frame=${SAVE_FRAME} loaded_frame=${SAVE_FRAME} crc_before=([0-9A-F]{8}) crc_after=\1 "; echo $?)"
check "NewSave: and goes on as the old build did (CRC ${old_crc:-none})" \
    "$(has "${SAVE_LOG}" "^TEST_MAP logic_crc frame=${FRAMES} crc=${old_crc:-none}$"; echo $?)"

# 4. A state that does not map: the variable renamed in the END triggers chunk only (the embedded map keeps its name).
UNMAPPED_HOME="$(profile unmapped)"
python3 -I - "$(save_folder "${SAVE_HOME}")/TestMapSaveLoad.sav" "$(save_folder "${UNMAPPED_HOME}")/Unmapped.sav" <<'EOF'
import sys
data = bytearray(open(sys.argv[1], "rb").read())
chunk = data.find(b"CHUNK_EndTriggers")
at = data.find(b"TensionPoints", chunk) if chunk >= 0 else -1
if at < 0:
    sys.exit("no TensionPoints in the END triggers chunk")
data[at:at + len(b"TensionPoints")] = b"TensionPointz"
open(sys.argv[2], "wb").write(data)
EOF
play Unmapped "${APP}" "${UNMAPPED_HOME}" -testMapLoadFile Unmapped.sav
UNMAPPED_LOG="${LOG_DIR}/Unmapped.log"
check "Unmapped: the load is refused with the player's message" \
    "$(has "${UNMAPPED_LOG}" "^TEST_MAP error: loading the save of frame ${SAVE_FRAME} failed \(code [0-9]+\) reason='This save.s END trigger state does not fit its map.s triggers, so it cannot be loaded\.'$"; echo $?)"
check "Unmapped: the log says why" \
    "$(has "${UNMAPPED_LOG}" '^\[EndTriggers\] ERROR the save game.s END trigger state cannot be loaded: the save.s variable "TensionPointz" is not in its trigger set compiled now$'; echo $?)"

# 5. A field this build does not know (as a newer build would add): the variable's "type" field renamed "tone".
UNKNOWN_HOME="$(profile unknown)"
python3 -I - "$(save_folder "${SAVE_HOME}")/TestMapSaveLoad.sav" "$(save_folder "${UNKNOWN_HOME}")/Unknown.sav" <<'EOF'
import sys
data = bytearray(open(sys.argv[1], "rb").read())
chunk = data.find(b"CHUNK_EndTriggers")
field = b"\x04\x00\x00\x00type"
at = data.find(field, chunk) if chunk >= 0 else -1
if at < 0:
    sys.exit("no field \"type\" in the END triggers chunk (not save version 4?)")
data[at:at + len(field)] = b"\x04\x00\x00\x00tone"
open(sys.argv[2], "wb").write(data)
EOF
play Unknown "${APP}" "${UNKNOWN_HOME}" -testMapLoadFile Unknown.sav
UNKNOWN_LOG="${LOG_DIR}/Unknown.log"
check "Unknown: the load is refused with the player's message" \
    "$(has "${UNKNOWN_LOG}" "^TEST_MAP error: loading the save of frame ${SAVE_FRAME} failed \(code [0-9]+\) reason='This save holds END trigger data this version of END does not know, so it cannot be loaded\.'$"; echo $?)"
check "Unknown: the log names the field" \
    "$(has "${UNKNOWN_LOG}" '^\[EndTriggers\] ERROR the save game.s END trigger state cannot be loaded: the record "variable" has the field "tone", which this build does not know$'; echo $?)"

# 6. A newer save version: the version byte of the END triggers chunk (after its name and its 4 byte size) raised.
NEWER_HOME="$(profile newer)"
python3 -I - "$(save_folder "${SAVE_HOME}")/TestMapSaveLoad.sav" "$(save_folder "${NEWER_HOME}")/Newer.sav" <<'EOF'
import sys
data = bytearray(open(sys.argv[1], "rb").read())
name = b"CHUNK_EndTriggers"
chunk = data.find(name)
if chunk < 0:
    sys.exit("no END triggers chunk")
data[chunk + len(name) + 4] = 200
open(sys.argv[2], "wb").write(data)
EOF
play Newer "${APP}" "${NEWER_HOME}" -testMapLoadFile Newer.sav
NEWER_LOG="${LOG_DIR}/Newer.log"
check "Newer: the load is refused with the player's message" \
    "$(has "${NEWER_LOG}" "^TEST_MAP error: loading the save of frame ${SAVE_FRAME} failed \(code [0-9]+\) reason='This save was made by a newer version of END and cannot be loaded by this one\.'$"; echo $?)"

echo "Failed checks: ${fail}"
exit "${fail}"
