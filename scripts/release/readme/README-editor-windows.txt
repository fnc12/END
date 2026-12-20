END Editor
{VERSION_TEXT} for Windows

The END Editor is the map editor of END (Empires Never Die), a free, open-source
engine and mod for Command & Conquer Generals Zero Hour. It opens every map of
Zero Hour, edits terrain, objects, a map's own units and its triggers, and saves
one .endmap file that END plays and sends to other players.
It does not include the game: it reads your own copy of Zero Hour.

WHAT YOU NEED
- Windows 10 (version 1903 or newer) or Windows 11, 64-bit, with Direct3D 11.
- Command & Conquer Generals Zero Hour, installed: from Steam (app 2732960),
  the EA App, Origin, The First Decade or the original discs.
- Nothing else: .NET is inside this folder.
- END itself, to play the maps you make (the Play button starts it). END's
  download for Windows has this editor already, in its Editor folder.

START
1. Unzip this folder next to END's Game folder and name it Editor (END\Game
   and END\Editor side by side, as END's download has them): the editor then
   finds END, its Play and END's own maps. Do not put it inside the game's
   folder.
2. Double-click "END Editor.exe".
3. Windows may say "Windows protected your PC" because the editor is not
   signed. Click "More info", then "Run anyway". This is asked only once.

THE GAME DATA
The editor opens the Zero Hour folder it used last, else the one END remembers
(%APPDATA%\END\Settings.ini: start END once and the editor finds the same
folder), else the folder the installer wrote in the registry, else Steam's.
If it finds none, it asks "Where is Zero Hour?": pick the Zero Hour folder
(the one with INIZH.big). File > Zero Hour Folder... changes it any time.
Most models are in the base game's archives: the editor finds Command &
Conquer Generals inside Zero Hour (Steam's ZH_Generals), next to it or in
Steam; else choose it with
File > Base Generals Folder...

PLAY
Play (Ctrl+R) starts END on the map you are editing: the END in the Game
folder next to the editor. If END is somewhere else, open Play Settings, click
"Choose..." next to "Game app" and pick END.exe. The map list shows END's own
maps (Straight to Hormuz and others) of that END.

YOUR MAPS
Save As puts a map into the game's Maps folder, where END lists it:
Documents\Command and Conquer Generals Zero Hour Data\Maps
The editor never writes into the game's own folder.

Source code and help: https://github.com/fnc12/END
The editor: https://endrts.com/editor/
License: GPL v3. Command & Conquer is a trademark of Electronic Arts.
END is not made or endorsed by EA.
