#!/usr/bin/env bash
# The END Editor in its Flatpak: Play starts the END Flatpak on the host (end-editor-play.sh) unless the user chose
# another game app in Play Settings.
export END_EDITOR_PLAY_APP="${END_EDITOR_PLAY_APP:-/app/bin/end-editor-play.sh}"
exec /app/bin/end-editor "$@"
