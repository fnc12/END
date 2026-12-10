#!/usr/bin/env bash
# The editor's Play from inside its Flatpak: the END Flatpak (studio.fnc.END) started on the host with the arguments the
# editor core gives the game (the test copy of the map in the game's user Maps folder, the faction, the AI...). Its
# output goes to the editor's log of the run, its exit code back to the editor. A silent check run
# (GENERALSX_NO_AUDIO) stays silent in the game too.
environment=()
if [[ -n "${GENERALSX_NO_AUDIO:-}" ]]; then
    environment=(--env=GENERALSX_NO_AUDIO="${GENERALSX_NO_AUDIO}")
fi
exec flatpak-spawn --host --watch-bus flatpak run "${environment[@]}" studio.fnc.END "$@"
