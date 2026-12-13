#!/bin/sh
# One END bot (a headless game) from a bot runtime (make-bot-runtime-linux.sh puts this file in it): the game with
# its own libraries, the glibc included, so the runtime runs on an older Linux than the one it was built on (the
# VPS: Ubuntu 24.04; the builder image: Ubuntu 26.04). bin/END's interpreter is this runtime's lib/ld-linux-x86-64.so.2
# at the path given when the runtime was made (so /proc/self/exe is bin/END and the game finds generalsx.big and
# EndMaps.big next to it).
#
#   run-end-bot.sh <game arguments>        e.g. -headless -noaudio -userDataDir <bot folder> -botRoom 1v1-hard
#
# Environment: CNC_GENERALS_ZH_PATH and CNC_GENERALS_PATH (the game data, required), END_BOT_WORK (the working
# folder, default $HOME/.end-bot-work: the game reads Data/Scripts/*.scb and Scripts.ini there, linked from the data).
set -eu
RUNTIME="$(cd "$(dirname "$0")" && pwd -P)"
: "${CNC_GENERALS_ZH_PATH:?the Zero Hour data folder}"
: "${CNC_GENERALS_PATH:?the Generals data folder}"
WORK="${END_BOT_WORK:-${HOME}/.end-bot-work}"
mkdir -p "${WORK}/Data/Scripts"
for loose in SkirmishScripts.scb MultiplayerScripts.scb Scripts.ini; do
    if [ -f "${CNC_GENERALS_ZH_PATH}/Data/Scripts/${loose}" ]; then
        ln -sfn "${CNC_GENERALS_ZH_PATH}/Data/Scripts/${loose}" "${WORK}/Data/Scripts/${loose}"
    fi
done
cd "${WORK}"
export LD_LIBRARY_PATH="${RUNTIME}/lib"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-dummy}"
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dummy}"
exec "${RUNTIME}/bin/END" "$@"
