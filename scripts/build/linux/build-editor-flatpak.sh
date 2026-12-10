#!/usr/bin/env bash
# GeneralsX @build fnc12 10/12/2026 The END Editor's Flatpak (flatpak/studio.fnc.END.Editor.yml): the Linux editor
# (Editor/linux) on the GNOME runtime, as a bundle file.
#
#   ./scripts/build/linux/build-editor-flatpak.sh [out.flatpak]
#
# Needs flatpak, flatpak-builder and the org.gnome.Platform//49 and org.gnome.Sdk//49 runtimes (flathub).
set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
OUT="${1:-${PROJECT_ROOT}/build/linux-x86_64-END-Editor.flatpak}"
MANIFEST="${PROJECT_ROOT}/flatpak/studio.fnc.END.Editor.yml"
BUILD_DIR="${PROJECT_ROOT}/build/flatpak-editor-builddir"
REPO_DIR="${PROJECT_ROOT}/build/flatpak-editor-repo"
STATE_DIR="${PROJECT_ROOT}/.flatpak-builder"

command -v flatpak-builder > /dev/null || { echo "flatpak-builder is not installed" >&2; exit 1; }
mkdir -p "$(dirname "${OUT}")"
flatpak-builder --user --force-clean --disable-rofiles-fuse --state-dir="${STATE_DIR}" --repo="${REPO_DIR}" \
    --default-branch=master "${BUILD_DIR}" "${MANIFEST}"
flatpak build-bundle "${REPO_DIR}" "${OUT}" studio.fnc.END.Editor master
ls -l "${OUT}"
