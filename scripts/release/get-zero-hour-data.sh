#!/usr/bin/env bash
# END: download Command & Conquer Generals Zero Hour's game data from YOUR OWN Steam account (app 2732960) into
# ~/GeneralsX/GeneralsZH, where END finds it. For a Mac or a Linux PC without the game installed through Steam.
# You must own Zero Hour on Steam. Your login goes only to Steam's own tool, steamcmd.
#
# Needs steamcmd:  macOS: brew install --cask steamcmd     Ubuntu/Debian: sudo apt install steamcmd
# Steam Guard asks for a code the first time.
set -euo pipefail

DEST="${HOME}/GeneralsX/GeneralsZH"
DOWNLOAD="${HOME}/GeneralsX/.steamcmd_zh"

if ! command -v steamcmd >/dev/null 2>&1; then
    echo "steamcmd is not installed."
    echo "  macOS:          brew install --cask steamcmd   (Homebrew: https://brew.sh)"
    echo "  Ubuntu/Debian:  sudo apt install steamcmd"
    read -r -p "Press Enter to close." _ || true
    exit 1
fi

read -r -p "Your Steam user name: " STEAM_USER
[[ -n "${STEAM_USER}" ]] || exit 1
mkdir -p "${DOWNLOAD}" "${DEST}"

# The game files are the same for every system: Steam's Windows depot.
steamcmd +@sSteamCmdForcePlatformType windows +force_install_dir "${DOWNLOAD}" +login "${STEAM_USER}" \
    +app_update 2732960 validate +quit

echo "Copying the game data to ${DEST} ..."
rsync -a --exclude="*.exe" --exclude="*.dll" "${DOWNLOAD}/" "${DEST}/"
if [[ -f "${DEST}/INIZH.big" ]]; then
    echo "Done. Start END now."
else
    echo "The download has no INIZH.big: is Zero Hour (app 2732960) in your Steam library?"
fi
read -r -p "Press Enter to close." _ || true
