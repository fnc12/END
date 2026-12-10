#!/usr/bin/env bash
# The editor's Play from inside its Flatpak: the END Flatpak (studio.fnc.END) started on the host with the arguments the
# editor core gives the game (the test copy of the map in the game's user Maps folder, the faction, the AI...). Its
# output goes to the editor's log of the run, its exit code back to the editor.
exec flatpak-spawn --host --watch-bus flatpak run studio.fnc.END "$@"
