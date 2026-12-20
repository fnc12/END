END Editor
{VERSION_TEXT} for macOS (Apple Silicon)

The END Editor is the map editor of END (Empires Never Die), a free, open-source
engine and mod for Command & Conquer Generals Zero Hour. It opens every map of
Zero Hour, edits terrain, objects, a map's own units and its triggers, and saves
one .endmap file that END plays and sends to other players.
It does not include the game: it reads your own copy of Zero Hour.

WHAT YOU NEED
- A Mac with Apple Silicon (M1 or newer), {MACOS_MINIMUM} or newer.
- Command & Conquer Generals Zero Hour from your own Steam account (app 2732960).
- END itself, to play the maps you make: the Play button starts END.app next
  to the editor, else /Applications/END.app. The map list shows END's own
  maps (Straight to Hormuz and others) of that END.

INSTALL
Double-click END-Editor-{VERSION}-macos-arm64.dmg. In its window, drag
"END Editor.app" onto the Applications folder next to it. Then eject the disk
image.

FIRST START
{MACOS_FIRST_START}

THE GAME DATA
The editor opens the Zero Hour folder it used last, else the one END remembers
(~/Library/Application Support/END/Settings.ini: start END once and the editor
finds the same folder), else ~/GeneralsX/GeneralsZH. If it finds none, it asks
"Where is Zero Hour?": pick the Zero Hour folder (the one with INIZH.big).
File > Zero Hour Folder... changes it any time. Most models are in the base
game's archives: the editor finds Command & Conquer Generals inside Zero Hour
(Steam's ZH_Generals) or next to it; else choose it with
File > Base Generals Folder...

YOUR MAPS
Save As puts a map into the game's Maps folder, where END lists it:
~/Library/Application Support/GeneralsX/GeneralsZH/Maps
The editor never writes into the game's own folder.

Source code and help: https://github.com/fnc12/END
The editor: https://endrts.com/editor/
License: GPL v3. Command & Conquer is a trademark of Electronic Arts.
END is not made or endorsed by EA.
