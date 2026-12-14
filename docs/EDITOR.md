# END Editor

The END Editor is the map editor of END (Empires Never Die). It opens every map of Zero Hour and of
the base game, edits terrain, objects, a map's own units and its triggers, and saves the result as one
`.endmap` file that the game plays and sends to other players. The Play button starts the game on the
map you are editing.

This page says what the editor does today. Things that are not built yet are marked **planned**.
The developer documentation, with every command, table and check, is [Editor/README.md](../Editor/README.md).

<!-- picture: the editor with Straight to Hormuz open (the owner chooses it) -->

## Platforms

| Platform | Today |
|---|---|
| macOS | The full editor (a native SwiftUI app, Metal view). |
| Windows | The full editor (a native WPF app on .NET 8, Direct3D 11 view). The same features as on macOS, except Export GIF and trackpad gestures. |
| Linux | The full editor (a native gtkmm-4 app, OpenGL 3.3 view, in a Flatpak). The same features as on Windows. The editor core's command line (`end-editor-cli`) with the agent server below runs there too. |

The window apps are thin: all editing logic is in one shared C++ core, so the three apps behave the
same. Ready-made builds come with END's releases, next to the game (https://endrts.com/editor/):
`END-Editor-<version>-windows-x64.zip` (self-contained, nothing else to install),
`END-Editor-<version>-macos-arm64.dmg` (signed and notarized) and `END-Editor-<version>-linux-x86_64.tar.gz`
(a Flatpak with `install.sh`); [docs/HOWTO/END-RELEASE.md](HOWTO/END-RELEASE.md) says how they are made.
They need Zero Hour installed: a first start opens the folder END remembers, or asks "Where is Zero Hour?".

## Opening maps

- The map list shows every map in the game's archives and your own Maps folder, with search.
  Any other `.map` or `.endmap` file opens with Open Map File.
- The editor reads the game's files itself: maps, INI files, models, textures. All 150 maps in the
  archives of Zero Hour and the base game open without warnings.
- The Objects mode lists every object of the game (units, buildings, props) with search, and shows
  its 3D model with every animation. On macOS, Export GIF saves an animation.
- The 3D view draws the terrain with its textures and blends, water, objects with their models and
  player colors, waypoints, roads and start positions. Large maps load in the background; the window
  does not freeze.
- File > New Map makes a map from nothing: size (up to 1024 x 1024 cells with the border), border,
  base height, ground texture and 2 to 8 start positions. The game lists it as a skirmish map.

## Terrain

- **Heights**: Raise, Lower, Plateau, Smooth and Ramp brushes, round or square, with width, feather and
  strength, as in EA's WorldBuilder. A stroke is one undo step.
- **Textures**: Paint, Fill, Eyedropper and Blend, with the palette of every ground texture of the game
  grouped like WorldBuilder's. The palette shows how much of the engine's terrain texture space the map
  uses and which textures would not fit.
- **Passability**: paint cells impassable or passable by hand, or back to what the slope gives. A red
  overlay shows every impassable cell, the way the game's pathfinder sees it.
- **Cliff textures**: stretch a texture along a steep slope, as WorldBuilder's cliff fill does.
- **Water**: draw a water area point by point or fill a basin at a height; change the height of an
  area later. The ground below the water line becomes water for the pathfinder.
- **Planned**: rivers, wave water, resizing a map, custom blend edges.

## Objects

- Place any object of the game or of the map with a right click, with its angle and owner. The owner
  can be a player of the map or a start position ("Start 2"): the object then goes to whoever starts
  there.
- Select by click, Shift-click, rubber band or Select All. Move, turn, copy, paste, duplicate and
  delete one object or a whole selection.
- The inspector edits angle, height above the ground, owner, name, script, health, the usual flags
  (indestructible, unsellable, powered and so on) and every other property of the object.
- Waypoints with paths, roads and bridges.
- **Players and start positions**: move start positions, add or remove them; the map's players and
  teams follow.

## A map's own objects (map.ini)

A map can have units, buildings and weapons of its own, or change the game's ones only for itself.
The editor writes them into the map's `map.ini` and `map.str`, which the game reads before the map
starts, so players need no mod.

- **Copy to This Map**: a copy of any game object under a new name, then change its name in the game,
  scale, color tint, cost, build time, health, armor and weapon damage.
- **Edit for This Map**: change a game object only on this map.
- **Command buttons**: give an object an ability of another object (for example Jarmen Kell's sniper
  shot on another infantry unit), or make a building build a new unit.
- Changed values are shown in purple, as in Warcraft III's object editor, and the game's own values
  stay visible read-only.
- The `map.ini` text is kept line for line: what the editor does not know stays as written, and an
  unchanged file is saved byte for byte. The editor warns about lines the game would stop reading at.
- Example: the tech shipyard and its four ships of *Straight to Hormuz* are objects of the map, defined
  in its `map.ini`.
- **Planned**: editing other fields and modules, prerequisites.

## END triggers

END has its own trigger system, in the style of Warcraft III, next to EA's scripts.

- A tree of categories and triggers. Each trigger has events, conditions and actions, with if, then
  and else.
- Each line reads as a sentence ("Set **TensionPoints** to **min(1000, TensionPoints + 10)**"); a click
  on an argument opens a dialog with presets (the map's areas, object types, players, strings), variables,
  functions, a value or the text.
- Every trigger also has a text form that you can edit and apply. A checker marks errors at their line
  and column before you play.
- Variables of the map, and start values of game values such as an oil derrick's income.
- The events and conditions use the engine's own terms (an object did die, KindOf, death type). Every
  engine term has a "?" that explains it in plain words.
- When a trigger fails during a test play, the editor shows the failing line in red with the game's
  message.
- EA's scripts of a map are shown read-only under **Legacy scripts**, sentence by sentence as
  WorldBuilder shows them. A WorldBuilder script file (`.scb`) can be imported through the agent
  interface.
- **Planned**: copy and paste of trigger lines, a button for the script import.

A part of the *Straight to Hormuz* triggers, in the text form:

```
trigger "Units lost" category "Tension" {
  events {
    object.did_die()
  }
  conditions {
    object.is_kind_of(event.object(), kind_of("INFANTRY")) or object.is_kind_of(event.object(), kind_of("VEHICLE"))
    area.contains(area("Center"), event.object())
  }
  actions {
    set TensionPoints = min(1000, TensionPoints + 10)
  }
}
```

## Polygon triggers

The named areas that scripts and triggers use (`area("Center")` above). Draw one point by point, move a
point, insert one on an edge, move the whole area, rename it. A layer shows all of them on the map, and
a list finds them by name. Water areas and rivers are shown with their own outline.

## Strings and map properties

Map > Map Properties edits the map's name as the game's map list shows it and the map's strings
(`map.str`), with a warning when a name has no text.

## Play

Play (Cmd+R, Ctrl+R on Windows) saves a test copy of the map with your unsaved edits and starts the
game on it, skipping the menus: your faction, color and start position, 0 to 7 computer opponents and
their difficulty. Play again closes the last game and starts a new one. Your own file is not touched.

## Undo

One undo history for the whole map: objects, terrain, water, the map's own objects, triggers, polygon
triggers, strings. Undo back to the last save and the map is not edited any more.

## The .endmap file

Save always writes an END map: one file (an SQLite database) with the map, its `map.ini`, `map.str`,
triggers and preview. The game loads it, and in LAN and online games it is sent to players who do not
have the map. EA `.map` files are opened, never written, and the editor never writes into the game's
folders. Opening and saving a map changes only what you edited: all 150 maps of the game's archives
save back byte for byte when nothing is changed.

## Pictures from models

New units need button pictures and portraits, and END does not ship EA's art. A map can ask for its
objects' pictures to be drawn from their 3D models: each player's game draws them from the game files
on that machine and keeps them in its cache. The ships of *Straight to Hormuz* get their pictures this
way. In the editor this works through the agent interface for now; a button is **planned**.

## The agent interface

The editor can be driven by a program, for example an AI assistant or a script. With
`END_EDITOR_AGENT=1` set, it runs a small HTTP server on `127.0.0.1:47800` (this machine only). A
program sends the same commands the window sends and reads the map's state as JSON, and you see its
edits on screen as they happen. Each edit command is one undo step, like an edit made by hand.

- Commands cover the whole editor: open and save maps, place and move objects, heights, textures,
  passability, water, polygon triggers, the map's objects, triggers, strings, Play.
- Reading: the map's objects, terrain at a point, a snapshot of the map's heights, passability, water
  and textures as text, the triggers, the scripts, the pictures drawn from models.
- `end-editor-cli --serve` runs the same server without a window (also on Linux).

*Straight to Hormuz* itself is built from nothing through this interface only, by
[scripts/qa/maps/hormuz/build_hormuz_map.py](../scripts/qa/maps/hormuz/build_hormuz_map.py).

The commands and endpoints are listed in [Editor/README.md](../Editor/README.md#agent-server).

## How it is tested

Every feature has core tests, and the macOS and Windows apps have UI checks that drive the real window
with mouse and keyboard input (Editor/README.md, "Test coverage"). Maps the editor makes are started in
the game headless in tests, and their game logic checksums are compared across platforms.

## Build the editor

The editor needs your own Zero Hour data (see the [README](../README.md#build-from-source)); it reads
the base game's archives too.

- macOS (Xcode command line tools, CMake): `Editor/macos/build.sh` makes
  `build/editor-macos/END Editor.app`.
- Windows (Visual Studio 2022 with the C++ x64 tools, CMake, the .NET 8 SDK):
  `powershell -ExecutionPolicy Bypass -File Editor\windows\build.ps1` makes
  `build\editor-windows\END Editor\END Editor.exe`.
- Linux (gtkmm-4, GCC 14): `cmake -S Editor/linux -B build/editor-linux -G Ninja && cmake --build build/editor-linux`
  makes `build/editor-linux/end-editor`; `scripts/build/linux/build-editor-flatpak.sh` its Flatpak.
- The command line on any platform:
  `cmake -S Editor/core -B build/editor-core && cmake --build build/editor-core`.

## Planned

- Rivers, wave water, resizing a map.
- More object fields, modules and prerequisites in the map's own objects.
- Buttons for what only the agent interface does now: replacing the whole `map.ini`, importing EA
  scripts, pictures from models.
- A model editor.
