#!/usr/bin/env bash
# Build EndMaps.big, the archive of END's official maps for the player packages (scripts/release/package_release.py).
#
#   ./scripts/release/build-end-maps.sh <end-editor-cli> <out/EndMaps.big>
#
# The maps are made from nothing with the END Editor's agent commands (scripts/qa/maps/hormuz/build_hormuz_map.py),
# from this machine's Zero Hour data: CNC_GENERALS_ZH_PATH / CNC_GENERALS_PATH (default ~/GeneralsX/GeneralsZH and
# ~/GeneralsX/Generals). No game file goes into the archive or the repository: only the END map files, as
# Maps\<name>\<name>.endmap, which the game lists among its official maps (MapCache::loadEndMapsFromArchives).
# Today: "Straight to Hormuz". Exit code 0 when the archive is written and holds every map.
set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CLI="${1:?usage: build-end-maps.sh <end-editor-cli> <out/EndMaps.big>}"
OUT="${2:?usage: build-end-maps.sh <end-editor-cli> <out/EndMaps.big>}"
ZH_DATA="$(cd "${CNC_GENERALS_ZH_PATH:-${HOME}/GeneralsX/GeneralsZH}" && pwd -P)" || { echo "Zero Hour data not found" >&2; exit 100; }
GEN_DATA="$(cd "${CNC_GENERALS_PATH:-${HOME}/GeneralsX/Generals}" && pwd -P)" || { echo "Generals data not found" >&2; exit 100; }
[[ -x "${CLI}" ]] || { echo "no end-editor-cli at ${CLI} (build Editor/core)" >&2; exit 100; }

WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT
mkdir -p "${WORK}/maps" "${WORK}/archive/Maps"

python3 -I "${PROJECT_ROOT}/scripts/qa/maps/hormuz/build_hormuz_map.py" "${CLI}" "${ZH_DATA}" "${GEN_DATA}" "${WORK}/maps"
NAME="Straight to Hormuz"
[[ -s "${WORK}/maps/${NAME}/${NAME}.endmap" ]] || { echo "the map was not written" >&2; exit 1; }
mkdir -p "${WORK}/archive/Maps/${NAME}"
cp "${WORK}/maps/${NAME}/${NAME}.endmap" "${WORK}/archive/Maps/${NAME}/"

mkdir -p "$(dirname "${OUT}")"
python3 -I "${PROJECT_ROOT}/scripts/tooling/build_big.py" pack "${WORK}/archive" "${OUT}"
shasum -a 256 "${WORK}/archive/Maps/${NAME}/${NAME}.endmap" 2>/dev/null || sha256sum "${WORK}/archive/Maps/${NAME}/${NAME}.endmap"
echo "EndMaps.big: ${OUT}"
