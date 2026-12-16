#!/usr/bin/env bash
# Rebuild BOTH of END's naval maps from this tree and put them into the owner's games, on the gaming PC and on this Mac
# (AGENTS.md, "Maps that share mechanics"): "Straight to Hormuz" ships inside the game in EndMaps.big, "Bay of Pigs" is a user map, and
# both carry the shared shipyard and naval data (scripts/qa/maps/shipyard/), so a fix of that data reaches the player
# only when both are rebuilt. EndMaps.big also holds END's other official maps (today the community map "Pripyat V3").
#
#   ./scripts/qa/maps/deliver_maps.sh [--check] [--pc-only | --mac-only] [end-editor-cli]
#
# 1. On this Mac, from nothing, as the release does: EndMaps.big (scripts/release/build-end-maps.sh) and
#    "Bay of Pigs.endmap" (bay_of_pigs/build_bay_of_pigs_map.py), with their SHA-256.
# 2. Uploaded into D:\END\staging\maps-<time>\ on the PC, then deliver_maps_to_pc.ps1 there: when the player's game
#    (an END.exe under D:\END\Game) runs, the files stay in that staging folder and nothing is replaced (exit code 3:
#    run this again later); otherwise EndMaps.big over the game's own one, Bay of Pigs into both user map folders
#    ([MyDocuments]\Command and Conquer Generals Zero Hour Data\Maps\Bay of Pigs\ and D:\END\UserData\Maps\Bay of
#    Pigs\), every copy checked by its SHA-256.
# 3. --check: the PC's game plays each map (also Pripyat V3 from EndMaps.big) headless for 300 frames (low priority, a throwaway user data folder) and must
#    print TEST_MAP ok. The staging folder is deleted after success.
# 4. This Mac: EndMaps.big into /Applications/END.app/Contents/Resources/ (where the release puts it; the bundle is
#    signed ad hoc again, as scripts/tooling/update-end-apps-macos.sh signs it) and Bay of Pigs into the user map folder
#    ~/Library/Application Support/GeneralsX/GeneralsZH/Maps/Bay of Pigs/. While END.app runs, nothing is replaced:
#    both wait in ~/GeneralsX/var/end-maps-staged/ (exit code 3; MAPS_FROM=~/GeneralsX/var/end-maps-staged
#    --mac-only installs them later without a rebuild). Other user maps are never touched.
#
# Environment: PC_HOST (default gaming-pc, an ssh host), CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (the Mac's game data,
# default ~/GeneralsX/GeneralsZH and ~/GeneralsX/Generals), KEEP_MAPS=<folder> to keep the built files there,
# MAPS_FROM=<folder> to deliver EndMaps.big and "Bay of Pigs.endmap" built before (no rebuild), END_APP (default
# /Applications/END.app), MAC_MAPS (default ~/Library/Application Support/GeneralsX/GeneralsZH/Maps).
# end-editor-cli: default build/editor-cli/end-editor-cli (cmake -S Editor/core -B build/editor-cli
# -DCMAKE_BUILD_TYPE=Release -DEND_EDITOR_BUILD_TESTS=OFF; cmake --build build/editor-cli --target end-editor-cli).
# Exit code: 0 delivered (and checked), 3 staged only somewhere (a game runs), anything else a failure.
set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
CHECK=""
TO_PC=1
TO_MAC=1
while [[ "${1:-}" == --* ]]; do
    case "$1" in
        --check) CHECK="-Check" ;;
        --pc-only) TO_MAC=0 ;;
        --mac-only) TO_PC=0 ;;
        *) echo "unknown option $1" >&2; exit 100 ;;
    esac
    shift
done
CLI="${1:-${PROJECT_ROOT}/build/editor-cli/end-editor-cli}"
PC_HOST="${PC_HOST:-gaming-pc}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -n "${MAPS_FROM:-}" || -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }
END_APP="${END_APP:-/Applications/END.app}"
MAC_MAPS="${MAC_MAPS:-${HOME}/Library/Application Support/GeneralsX/GeneralsZH/Maps}"
MAC_STAGED="${HOME}/GeneralsX/var/end-maps-staged"
SSH=(ssh -o BatchMode=yes -o ConnectTimeout=15 "${PC_HOST}")
if [[ "${TO_PC}" == 1 ]]; then
    "${SSH[@]}" "exit 0" 2>/dev/null || { echo "the gaming PC (${PC_HOST}) does not answer" >&2; exit 100; }
fi

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
BOP="Bay of Pigs"
sha256() { shasum -a 256 "$1" | cut -d' ' -f1; }

if [[ -n "${MAPS_FROM:-}" ]]; then
    echo "== the maps of ${MAPS_FROM}"
    mkdir -p "${WORK}/maps/${BOP}"
    cp "${MAPS_FROM}/EndMaps.big" "${WORK}/EndMaps.big"
    cp "${MAPS_FROM}/${BOP}.endmap" "${WORK}/maps/${BOP}/${BOP}.endmap"
else
    echo "== building EndMaps.big (Straight to Hormuz, Pripyat V3) and ${BOP} from $(git -C "${PROJECT_ROOT}" rev-parse --short HEAD)"
    nice -n 10 "${PROJECT_ROOT}/scripts/release/build-end-maps.sh" "${CLI}" "${WORK}/EndMaps.big" > "${WORK}/hormuz.log" 2>&1 \
        || { tail -30 "${WORK}/hormuz.log"; echo "EndMaps.big was not built" >&2; exit 1; }
    nice -n 10 python3 -I "${PROJECT_ROOT}/scripts/qa/maps/bay_of_pigs/build_bay_of_pigs_map.py" "${CLI}" "${ZH_DATA}" \
        "${GEN_DATA}" "${WORK}/maps" > "${WORK}/bay-of-pigs.log" 2>&1 \
        || { tail -30 "${WORK}/bay-of-pigs.log"; echo "${BOP} was not built" >&2; exit 1; }
fi
BOP_MAP="${WORK}/maps/${BOP}/${BOP}.endmap"
[[ -s "${BOP_MAP}" ]] || { echo "${BOP} was not written" >&2; exit 1; }
for official in "Straight to Hormuz" "Pripyat V3"; do
    python3 -I "${PROJECT_ROOT}/scripts/tooling/build_big.py" list "${WORK}/EndMaps.big" | grep -q "${official}.endmap" \
        || { echo "EndMaps.big holds no ${official}" >&2; exit 1; }
done
END_MAPS_HASH="$(sha256 "${WORK}/EndMaps.big")"
BOP_HASH="$(sha256 "${BOP_MAP}")"
echo "EndMaps.big        ${END_MAPS_HASH}"
echo "${BOP}.endmap ${BOP_HASH}"
if [[ -n "${KEEP_MAPS:-}" ]]; then
    mkdir -p "${KEEP_MAPS}" && cp "${WORK}/EndMaps.big" "${BOP_MAP}" "${KEEP_MAPS}/"
fi

result=0
if [[ "${TO_PC}" == 1 ]]; then
    STAGING="D:\\END\\staging\\maps-$(date +%Y%m%d-%H%M%S)"
    STAGING_SCP="/${STAGING//\\//}"
    echo "== uploading to ${PC_HOST}:${STAGING}"
    "${SSH[@]}" "powershell -NoProfile -Command \"New-Item -ItemType Directory -Force '${STAGING}' | Out-Null\""
    scp -q -o BatchMode=yes "${WORK}/EndMaps.big" "${BOP_MAP}" "${PROJECT_ROOT}/scripts/qa/maps/deliver_maps_to_pc.ps1" \
        "${PROJECT_ROOT}/scripts/qa/windows-low-priority.ps1" "${PC_HOST}:${STAGING_SCP}/"

    echo "== installing"
    status=0
    "${SSH[@]}" "powershell -NoProfile -ExecutionPolicy Bypass -File \"${STAGING}\\deliver_maps_to_pc.ps1\" -Staging \"${STAGING}\" -EndMapsHash ${END_MAPS_HASH} -BayOfPigsHash ${BOP_HASH} ${CHECK}" \
        || status=$?
    case "${status}" in
        0) echo "delivered: EndMaps.big and ${BOP} on ${PC_HOST}" ;;
        3) echo "the game runs on ${PC_HOST}: the maps wait in ${STAGING}; run this again when it is closed" ;;
        *) echo "FAILED (exit ${status}); the files stay in ${STAGING}" >&2 ;;
    esac
    result="${status}"
fi

# This Mac: END.app's EndMaps.big and the user map, unless END.app runs.
install_mac_file() {  # install_mac_file <source> <target> <hash>
    local old="none"
    [[ -f "$2" ]] && old="$(sha256 "$2")"
    mkdir -p "$(dirname "$2")" && cp -f "$1" "$2"
    if [[ "$(sha256 "$2")" == "$3" ]]; then
        echo "OK   $2  $3 (was ${old})"
    else
        echo "FAIL $2  $(sha256 "$2"), expected $3" >&2
        return 1
    fi
}
if [[ "${TO_MAC}" == 1 ]]; then
    echo "== this Mac"
    if pgrep -qf -- "${END_APP}/Contents/"; then
        mkdir -p "${MAC_STAGED}"
        cp -f "${WORK}/EndMaps.big" "${BOP_MAP}" "${MAC_STAGED}/"
        echo "END.app runs: the maps wait in ${MAC_STAGED}; when it is closed:"
        echo "  MAPS_FROM=${MAC_STAGED} $0 --mac-only"
        [[ "${result}" == 0 ]] && result=3
    else
        mac_status=0
        if [[ -d "${END_APP}" ]]; then
            install_mac_file "${WORK}/EndMaps.big" "${END_APP}/Contents/Resources/EndMaps.big" "${END_MAPS_HASH}" || mac_status=1
            codesign --force --sign - "${END_APP}" > /dev/null 2>&1 && codesign --verify --deep --strict "${END_APP}" > /dev/null 2>&1 \
                || { echo "FAIL the ad hoc signature of ${END_APP}" >&2; mac_status=1; }
        else
            echo "no ${END_APP}: EndMaps.big not installed on this Mac"
        fi
        install_mac_file "${BOP_MAP}" "${MAC_MAPS}/${BOP}/${BOP}.endmap" "${BOP_HASH}" || mac_status=1
        if [[ "${mac_status}" == 0 ]]; then
            [[ "${MAPS_FROM:-}" == "${MAC_STAGED}" ]] && rm -rf "${MAC_STAGED}"
        else
            result=1
        fi
    fi
fi
exit "${result}"
