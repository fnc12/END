END Editor
{VERSION_TEXT} for Linux (x86_64)

The END Editor is the map editor of END (Empires Never Die), a free, open-source
engine and mod for Command & Conquer Generals Zero Hour. It opens every map of
Zero Hour, edits terrain, objects, a map's own units and its triggers, and saves
one .endmap file that END plays and sends to other players.
It does not include the game: it reads your own copy of Zero Hour.

WHAT YOU NEED
- A 64-bit Linux with Flatpak and OpenGL 3.3 (Mesa or NVIDIA).
  The editor comes as a Flatpak, so it runs on any distribution.
- Command & Conquer Generals Zero Hour from your own Steam account (app 2732960).
- END itself (its Flatpak, studio.fnc.END), to play the maps you make. END's
  download for Linux has this editor already and installs both.

INSTALL
    tar -xzf END-Editor-{VERSION}-linux-x86_64.tar.gz
    cd END-Editor-{VERSION}
    ./install.sh
It installs the editor for your user only. The first time, Flatpak downloads
the runtime it needs (GNOME 51) from Flathub.

START
From your applications menu ("END Editor"), or:
    flatpak run studio.fnc.END.Editor

THE GAME DATA
The editor opens the Zero Hour folder it used last, else the one END remembers
(END's Settings.ini: start END once and the editor finds the same folder),
else ~/GeneralsX/GeneralsZH, else Zero Hour in your Steam libraries. If it
finds none, it asks "Where is Zero Hour?": pick the Zero Hour folder (the one
with INIZH.big). The Zero Hour Folder... menu item changes it any time.
Most models are in the base game's archives: the editor finds Command &
Conquer Generals inside Zero Hour (Steam's ZH_Generals), next to it or in
Steam; else choose it with
Base Generals Folder...

PLAY
Play (Ctrl+R) starts the END Flatpak on the map you are editing. The map list
shows END's own maps (Straight to Hormuz and others) of that END.

YOUR MAPS
Save As puts a map into END's Maps folder, where END lists it:
~/.var/app/studio.fnc.END/data/GeneralsX/GeneralsZH/Maps
The editor never writes into the game's own folder.

Source code and help: https://github.com/fnc12/END
The editor: https://endrts.com/editor/
License: GPL v3. Command & Conquer is a trademark of Electronic Arts.
END is not made or endorsed by EA.
