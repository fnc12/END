# END Editor

The editor of "Empires Never Die" (see `docs/WORKDIR/planning/PLAN-023_MOD_IDEAS_ASSESSMENT.md`,
idea 13). Native clients of one C++ core: macOS (SwiftUI), Windows (WPF, C#) and Linux (gtkmm-4). No Qt.

## Layout

- `core/` — headless C++20 library with all editor logic. It reads the game data itself
  (`.big` archives and loose files) and does not link the game engine.
  - Core → client: a SQLite file (WAL). The core is the only writer; the client reads it with
    its own connection each tick. Tables: `status`, `objects`, `warnings`, the preview's
    `model`, `model_parts`, `model_bones`, `model_textures`, `model_animations`, and the map's
    `maps`, `map`, `map_textures`, `map_terrain`, `map_water`, `map_objects`,
    `map_object_properties`, `map_models`, `map_model_parts`, `map_model_textures`,
    `map_players`, `map_warnings`, and the user's editing state `map_editor`, `map_selection`,
    `map_links`, `road_types`, and the Play button's `play` (its settings, kept across
    sessions, and the last run), `factions` and `player_colors`, and the open map's own objects
    (its map.ini and map.str, step 9): `layer`, `layer_weapons`, `layer_notes`, `command_sets`,
    `command_buttons`, `armors`, and the open map's scripts (step 10, read-only): `map_script_players`,
    `map_scripts`, `map_script_lines`, `map_script_parts`, `map_script_hints`, and its END triggers (step 11):
    `map_trigger_categories`, `map_triggers`, `map_trigger_lines`, `map_trigger_parts`, `map_trigger_errors`,
    `map_trigger_variables`, `map_predefined_variables`, `map_trigger_presets`, `map_trigger_apply`,
    `trigger_functions`, and the last test play's runtime errors `map_trigger_run_errors`, and its polygon triggers
    (step 12): `map_polygons`, `map_polygon_points`, `map_polygon_draft`, `polygon_trigger_terms`, and its properties
    and strings (step 13): `map_properties`, `map_world_info`, `map_strings`, `editor_terms`, and what a new map starts
    from (step 16): `terrain_textures`, `new_map` (`core/src/storage.h`).
  - Client → core: tab separated commands through the C ABI
    (`core/include/end_editor/editor_core_c.h`): `game.open`, `model.open`, `model.animation`,
    `map.open`, `maps.user`, `map.place`, `map.move`, `map.rotate`, `map.delete`, `map.undo`,
    `map.redo`, `map.save`, `map.save_as` (both write an END map, `.endmap`), `map.play`, `play.*` (`play.read_log`: a game
    output file's END trigger errors), and the client's input:
    `map.press`/`drag`/`release`/`click_right`, `edit.*`, `placement.*`, `selection.*`,
    `waypoint.link`, `note.clear`, the map's own objects `mapobj.*` (step 9), its WorldInfo and strings `map.world_info.*`,
    `map.str.*` (step 13), its END triggers `triggers.*` (step 11), its
    polygon triggers `polygon.*` and `placement.polygon` (step 12), its water `water.*` and `terrain.tool` (step 15), a new
    map `map.new` and the start positions `map.start`, `map.starts` (step 16), and
    `agent.start`/`agent.stop` (the agent server below). Each command is parsed once, at that boundary, into a typed
    value (`core/src/commands.h`: a `std::variant` of one struct per command with its typed
    fields); a malformed one is refused with its error before anything runs, and the core's jobs
    and the map editor get only those values.
  - **Command format**: one line of text, the name and then its arguments separated by tabs. Inside an
    argument a line break is written `\n`, a tab `\t` and a backslash `\\` ("just pass the newline as a
    character"); any other backslash, and a line break as it is, is refused with `error:bad_argument` and a
    note that says what to write. So one command carries a whole multi-line trigger text
    (`triggers.set_text`), a comment of several lines, a name with a backslash or a Windows path
    (`C:\\Users\\me\\Maps\\x.endmap`). The escapes are decoded once, when the command is read
    (`core/src/command_argument_codec.h`, `CommandArgumentCodec`: split at the tabs, then decoded), so the
    rest of the core sees plain text; the clients escape every argument they send (macOS `editorCommand`,
    Windows `CommandText.Of`, the CLI's `arg`; a `\r\n` is one line break). The `triggers.*` and
    `polygon.*` commands' last argument is still the rest of the line, tabs included.
  - Editing state and rules live in the core too (`core/src/map_editor.h`): the placement tool,
    a right click waiting for an object, the selection, mouse gestures, the clipboard and the
    note shown to the user. The client turns events into commands, adding only what needs its
    camera (the ground point under the cursor, the objects under it or inside a rubber band),
    and draws what the store says.
  - `end_editor_update()` runs queued work; the client calls it once per tick. Long work is done a
    slice per update (about 40 ms and at most 4 MB of the store): a map is read and built in the
    first update of `map.open` and written into the store in the next ones (the map row stays
    "loading" with its `progress`), then its models; a newer `map.open` drops it, a `model.open`
    sent meanwhile goes first.
  - The core is not thread safe, and both clients call it from a thread of their own, never the UI
    thread: every `end_editor_send` and `end_editor_update` and the store reads for the UI run on
    one serial queue (macOS `macos/CoreQueue.swift`, Windows `EndEditor/Core/CoreQueue.cs`), and the
    UI thread gets only what changed. While the queue has work it runs update after update.
  - SQLite: one pinned release for the core and both clients, never the system's (below).
- `../Core/Libraries/Source/EndTriggers/` — the END trigger model, shared with the engine later
  (`docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md`, phase 1): the trigger tree (`etg::TriggerMap`), the
  function table (the Strait of Hormuz set), the text form (parser and canonical printer) and the
  checker. Plain C++20 without dependencies; the core links it (`end_triggers`) and its tests are in the
  core's suite (`core/tests/end_triggers_*_tests.cpp`). The editor's trigger tables, commands and the
  Triggers pane: step 11.
- `macos/` — SwiftUI client. Links the core's static library and the same static pinned SQLite.
- `linux/` - gtkmm-4 client (C++20): links the core's static library and calls its C ABI from a core thread of its own
  (`src/core/core_queue.cpp`), reads the store with its own read-only connection through sqlite_orm and the core's
  `storage.h` row types on the pinned SQLite (`src/core/store_reader.cpp`), and draws with OpenGL 3.3 in a GtkGLArea
  (`src/render/`: the Metal and HLSL shaders ported to GLSL; the labels and the rubber band with Cairo over it). Like
  the other clients it decides nothing: input becomes the same commands. "Step 20" below.
- `windows/` — WPF client (.NET 8, C#): `EndEditor/`. Calls the core's DLL (`end_editor_core_c.dll`,
  the same C ABI) through P/Invoke, reads the store with Microsoft.Data.Sqlite.Core (read-only) on
  the pinned SQLite (`end_sqlite3.dll`) and draws
  with Direct3D 11 (Vortice.Windows) in a Win32 child window; the Metal shaders are ported to HLSL
  (`Render/Shaders.cs`). Like the macOS client it decides nothing: input becomes the same commands.

## Build

```bash
# core + tests + command line harness
cmake -S Editor/core -B build/editor-core -DCMAKE_BUILD_TYPE=Debug
cmake --build build/editor-core
ctest --test-dir build/editor-core --output-on-failure
build/editor-core/end-editor-cli ~/GeneralsX/GeneralsZH --base ~/GeneralsX/Generals   # what the store holds
build/editor-core/end-editor-cli ~/GeneralsX/GeneralsZH --base ~/GeneralsX/Generals \
    --object AmericaTankCrusader          # one object's model: parts, textures, animations
build/editor-core/end-editor-cli ~/GeneralsX/GeneralsZH --base ~/GeneralsX/Generals --all-models
build/editor-core/end-editor-cli ~/GeneralsX/GeneralsZH --base ~/GeneralsX/Generals \
    --map "maps/tournament desert/tournament desert.map"   # one map: sizes, objects, models, warnings
build/editor-core/end-editor-cli ~/GeneralsX/GeneralsZH --base ~/GeneralsX/Generals --all-maps
# every map saved unchanged and compared with the original; every map edited, saved, read back
build/editor-core/end-editor-cli ~/GeneralsX/GeneralsZH --base ~/GeneralsX/Generals --roundtrip-maps /tmp/rt
build/editor-core/end-editor-cli ~/GeneralsX/GeneralsZH --base ~/GeneralsX/Generals --edit-maps /tmp/ed
# every map's terrain (HeightMapData, BlendTileData) read into the core's model and encoded again
build/editor-core/end-editor-cli ~/GeneralsX/GeneralsZH --base ~/GeneralsX/Generals --reencode-terrain
# an END map file for the game's test maps (no game folder): an EA .map (and its map.ini) with a
# trigger set in the text form, and optionally one more raw trigger row (scripts/qa/maps/run-end-trigger-tests-macos.sh)
build/editor-core/end-editor-cli --end-map in.map triggers.etg out.endmap [raw-row.txt]

# macOS app -> build/editor-macos/END Editor.app
Editor/macos/build.sh
```

Linux (gtkmm-4, libepoxy, glm, GCC 14 or later; `Editor/linux/Dockerfile` is the Ubuntu 24.04 environment):

```bash
# the core (and its CLI), the client build/editor-linux/end-editor and its tests
cmake -S Editor/linux -B build/editor-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/editor-linux
ctest --test-dir build/editor-linux --output-on-failure
# the UI check and the light and dark screenshots on the Hormuz map, headless (Xvfb)
Editor/linux/run-ui-checks.sh build/editor-linux ~/GeneralsX/GeneralsZH ~/GeneralsX/Generals /tmp/shots
# the Flatpak studio.fnc.END.Editor (GNOME 51 runtime)
scripts/build/linux/build-editor-flatpak.sh build/linux-x86_64-END-Editor.flatpak
```

Windows (Visual Studio 2022 or its Build Tools with the C++ x64 tools, CMake, the .NET 8 SDK or later):

```powershell
# core DLL + tests (run) + CLI with MSVC x64, then the app published self-contained:
# build\editor-windows\END Editor\END Editor.exe
powershell -ExecutionPolicy Bypass -File Editor\windows\build.ps1 [-Out <folder>] [-Build <folder>] [-SkipTests]
```

**SQLite: one pinned build, never the system's.** `cmake/sqlite.cmake` at the repository root pins
the amalgamation (3.54.1, URL and SHA-256) and its compile options (`SQLITE_DQS=0`,
`SQLITE_DEFAULT_PAGE_SIZE=4096`, `SQLITE_DEFAULT_FOREIGN_KEYS=1`, `SQLITE_OMIT_LOAD_EXTENSION`,
`SQLITE_THREADSAFE=1`) and builds them as the static library `end_sqlite3`, on every platform
(Apple included). So the core needs the repository's `cmake/` folder next to `Editor/`.
- The core links it; `end_editor_initialize()` refuses to start (false, the reason on stderr) when the
  SQLite linked is not that build (`core/src/pinned_sqlite.cpp`: version, source id, options), and
  `end_editor_sqlite_version()` gives the clients the pinned version. Test: `[sqlite]` in `core/tests/pinned_sqlite_tests.cpp`.
- macOS: the app links the same `libend_sqlite3.a` (`build/editor-core-release/lib`) and gets
  `sqlite3.h` through `macos/bridge.h` (copied to `build/editor-core-release/include`); no
  `import SQLite3`, no `-lsqlite3`. `build.sh` fails if the binary links `libsqlite3` or lacks the
  pinned SQLite. The store reader (`StoreReader`) stops the app when its SQLite is not the core's.
- Windows: the core's CMake also builds the same source as `end_sqlite3.dll` (every SQLite function
  exported), shipped next to `end_editor_core_c.dll`. From NuGet come only `Microsoft.Data.Sqlite.Core`
  (the ADO layer) and `SQLitePCLRaw.provider.dynamic_cdecl`; `EndEditor/Core/PinnedSqlite.cs` loads
  `end_sqlite3.dll` by its full path before any connection, binds the provider to it and checks its
  version against the core's (the app exits with the reason otherwise). `build.ps1` fails if a NuGet
  `e_sqlite3` lands in the app.
- The clients read the store with their own read-only connection by design (the core is the only
  writer, the client draws what the store says), so they need SQLite; the same build keeps the file
  format and behavior one.
- The UI checks (`--ui-check` on both platforms) start with the check "SQLite: the store is read
  with the pinned 3.54.1".
- Updating SQLite: change the version, URL and hash in `cmake/sqlite.cmake` on purpose (the latest
  release when it is pinned), then run the core tests and the UI checks on macOS and Windows.

On Windows the core gets zlib from its sources when the system has none (one of the 150 maps is "ZL"
compressed), and the executables run with the UTF-8 code page (`core/src/utf8.manifest`, the app's
`app.manifest`): paths cross the C ABI as UTF-8 and the core opens files with narrow paths, so a
Documents folder like OneDrive's `Документы` works.

Code style: the C and C++ sources (`core/`, `macos/bridge.h`, and the shared
`Core/Libraries/Source/EndTriggers/`) are formatted with clang-format and the repository's
`.clang-format`, a copy of sqlite_orm's (v1.9.1). `Editor/format.sh` formats them in place;
`Editor/format.sh --check` changes nothing and fails when a file is not formatted (what CI can
run). It uses Homebrew's LLVM clang-format (`brew install llvm`), or the one in `CLANG_FORMAT`.
Outside these folders `scripts/format-changed.sh` formats the C++ files a change touches.
The store is read and written only through sqlite_orm (`core/src/storage.h`), no SQL text.

The tests make their own small archives, W3D files, textures and maps (plain and
RefPack-compressed, `core/tests/test_map_writer.h`) and need no game data. The core links zlib
when CMake finds it (always on macOS); without it the rare "ZL" compressed maps are reported as
unsupported. The app
opens the last game folder it used, or `~/GeneralsX/GeneralsZH`. Most models and textures are
in the base game's archives, so the base Generals folder is read too: found next to the Zero
Hour folder ("Generals" or Steam's "Command and Conquer Generals") or chosen in "Game Folders".

`END Editor --snapshot <zh> <base> <model> <animation|-> <frame> <out.png>` renders one frame
without a window (checks on a machine nobody is watching).
`END Editor --gif <zh> <base> <model> <animation> <square|wide> <out.gif>` writes the same GIF
as the preview's "Export GIF" button, from the default camera.
`END Editor --map-snapshot <zh> <base> <map path> <out.png> [--top] [--look <x> <y> <distance>
<yaw°> <pitch°>] [--size <w>x<h>] [--pick <x> <y>]` opens a map, waits for all its models and
renders it: the default view, top-down, or looking at a world point. `--pick` clicks at a pixel
(origin top left), prints the selected object and its properties and draws its box. The map
path is one of the `maps` table (`maps/<name>/<name>.map`) or a .map file.

Two checks open the real window and drive it from inside the app (input through its own event
queue; for a machine nobody is watching, like the gui-sandbox VM):
`END Editor --perf <zh> <base> <map path> <out.txt>` measures idle, a drag over the map and
scrolling the map list and the object table: display-link frame intervals and missed vsyncs,
map frames, model changes and main-thread busy and CPU time.
`END Editor --ui-check <zh> <base> <map path> <template> <save name> <game app> <out.txt>` uses
the window only as a user does, never model properties: mouse and key events posted to the app's
own queue at the places the views show things, clicks on the real controls, and for controls
SwiftUI draws itself (pop-ups, buttons in forms and popovers, steppers, segments) the
Accessibility API on the app's own process (AXUIElement, what VoiceOver uses: SwiftUI builds its
accessibility tree only for such a client; requests to the own process are answered in place, so
no permission is needed). A pop-up or menu is opened like that; once AppKit tracks its menu, the
item is chosen the way AppKit does after a click on it. It walks every feature of the
"Test coverage" table below that is marked "ui"; the exit code is the number of failed checks.
Run in the gui-sandbox VM (the game app given is the one Play starts). The editor started with any
`--` option (macOS: the checks, `--perf`, `--snapshot`, ...; Windows: the UI checks) sets `GENERALSX_NO_AUDIO=1`, so the games its
Play starts inherit it and stay silent (the game's `-noaudio`); a Play by a person keeps its sound.

```bash
open -W -n "END Editor.app" --args --ui-check ~/generalszh-test/GeneralsZH \
    ~/generalszh-test/home/GeneralsX/Generals "maps/tournament desert/tournament desert.map" \
    AmericaTankCrusader UICheckStep6 ~/editor-step6/GeneralsXZH.app ~/editor-step6/ui.txt
```

## Agent server

A local HTTP server inside the core lets a program (an AI agent such as Claude, a script) drive a
**running** editor: it sends the same text commands the UI sends and reads the state, and the user
sees its edits on screen as they happen. It is off unless asked for.

- **On**: `END_EDITOR_AGENT=1` in the environment of the app (or of anything that calls
  `end_editor_initialize`) listens on **127.0.0.1:47800**, `END_EDITOR_AGENT=<port>` on that port
  (`0`, `off` or unset: off). The command `agent.start[\t<port>]` starts it too (`0`: a free port),
  `agent.stop` stops it; `end_editor_agent_port()` says the port (0 off).
  macOS: `open -n "END Editor.app" --env END_EDITOR_AGENT=1`; Windows:
  `set END_EDITOR_AGENT=1` then start `END Editor.exe`; headless (no window):
  `end-editor-cli <zh> --base <base> --serve 47800`.
- **Only this machine**: it binds 127.0.0.1 only, and refuses (403) a request with an `Origin` header
  (a web page's `fetch` or form) or a `Host` other than `127.0.0.1`/`localhost` (DNS rebinding), so
  a browser cannot drive it. Any local program can, like any local program can write the store.
- **No thread, nothing blocks.** The server is libhv's event loop (`core/src/agent/agent_server.cpp`,
  built the way libhv's `examples/tinyhttpd.c` is: `hloop_create_tcp_server`, read/write/close
  callbacks) advanced inside `end_editor_update()` with `hloop_process_events(loop, 0)`: a poll of its
  sockets that never waits. An update first polls the server (accepts, reads; complete requests are
  read once into typed values, `core/src/agent/request_parser.h`, and answered or kept waiting), then
  runs the core's job, then answers the waiting requests whose work is done. A request that needs work over
  several updates (`map.open` writes the map a slice per update) is answered when that work is done,
  and other requests are answered meanwhile, in the same updates. Sockets are non-blocking; a reply the
  socket does not take at once is sent by the next polls. libhv is fetched like the other
  dependencies (CMake FetchContent, release v1.3.4) and only its C core is built (no HTTP, C++ or TLS
  library of its own).
- **Ticks.** Both clients already tick the core every 100 ms when it is idle (macOS: a main-thread
  Timer, Windows: a DispatcherTimer) and update after update while it has work. While the server is on,
  the core's queue also ticks it every 20 ms itself (macOS: a DispatchSourceTimer on the core queue, plus
  a ProcessInfo activity against App Nap; Windows: a timer posting to the core thread), so requests are
  answered while the UI thread is busy or a menu is open; an idle tick is one poll of the sockets.
  Measured in the gui-sandbox VM (the idle app, game open, two rounds): 0.20–0.29 s of CPU in 10 s
  with the server off, 0.32–0.43 s with it on (about 1.3 % of one core more); an idle `GET /state`
  took 19 ms median (3–38 ms, 50 requests).
- **Clients**: a map the client did not open itself (an agent's `map.open`) switches the macOS window to
  its Maps mode, so it is shown.
- **Code** (`core/src/agent/`): `AgentService` is what the core holds while the server is on: the
  transport (`AgentServer`), the `RequestParser`, the `AgentRouter` and the requests whose answer
  waits. The router answers a typed request with what to send (a status and JSON) or with what the
  answer waits for; it reaches the editor only through `agent::EditorControl` (run a command, is the
  work done, the pending jobs, the trigger text; `EditorCore` implements it) and the store only
  through readers (`readers/`: state, map, catalog, scripts, triggers, terrain; `Store*Reader` read the store
  with sqlite_orm), each injected by reference, so its tests use fakes
  (`tests/agent_router_tests.cpp`). The readers return models (`model/`, one type per header), and
  the JSON is nlohmann/json (`cmake/nlohmann_json.cmake`, v3.12.0, pinned): `to_json`/`from_json`
  overloads per area in `json/`, so an answer is a model assigned to a `Json` (an `ordered_json`:
  the fields in the order they are written; `tests/agent_json_tests.cpp` checks each shape). An
  exception while answering (nlohmann's, the store's) is a **500** `{"ok":false,"error":"json_error"
  or "internal_error","message":...}`, and the update goes on. Whole numbers of a real field are
  written with a `.0` (`"y":7.0`), the same JSON number as before.
- **Why the HTTP is read by hand.** libhv has an HTTP server (its C++ part, `http/server`), but it
  runs its own event loops: `http_server_run` starts worker threads, or with `wait` runs a loop on
  the caller's thread until the server is stopped, and there is no call that advances it once from
  someone else's tick, which is what the core's update needs. Building it would also bring libhv's
  whole C++ layer and its own copy of nlohmann/json. The editor needs little of HTTP (a request line,
  a few headers, a `Content-Length` body, keep-alive, `100-continue`, the checks above), which
  `AgentServer::readRequest` reads in one pass over the connection's buffer; chunked bodies are
  refused (501).

Endpoints (JSON answers; `ok` false with an `error` when refused):

| Request | What it does |
|---|---|
| `POST /command` | the body is **one command line**, tab separated, exactly as `include/end_editor/editor_core_c.h` lists them (`map.open`, `map.place`, `map.move`, `selection.set`, `map.save`, `map.undo`, ...); inside an argument `\n` is a line break, `\t` a tab, `\\` a backslash (above, "Command format"), so a whole trigger text is one request; a body with a line break as it is (two lines) is refused (400 `one_command`). Query: `wait=none\|work\|models` (default `work`), `timeout=<ms>` (default 30000, at most 600000). |
| `GET /wait` | answers once the work is done: `until=work\|models`, `timeout=<ms>`. |
| `GET /state` | status, map (without blobs), editor (tool, note, selection count..., step 19: `passability_mode`, `passability_shown`, `passability_visible`), model, play, `pending_jobs`. |
| `GET /map/objects[?template=<name>]` | the open map's objects (id, template, kind, x, y, z, height, angle in radians, owner, flags, start). |
| `GET /map/objects/<id>` | one object with its properties (404 when there is none). |
| `GET /map/layer` | the open map's own objects (layer, fields, weapons, command set buttons), its map.ini and map.str text, the notes. |
| `GET /map/slots` | the open map's slot rules: `slot_rules` with its `slots` (position, controller, controller_locked, factions, faction_hidden, difficulty, difficulty_locked, start_positions, teams, starting_objects, starting_money, as in the END map's map_slots), its `rules` (key, value: `victory` = `triggers`, no row is victory by the engine; `general_powers` = `off`, no row is the general's powers as always; `radar` = `on`, no row is the radar as always) and `problem` (why the game cannot play them, "" when it can; map.save refuses the map while it is not ""). Made with `map.slots.*` and `map.rules.set` ("Slot rules"). 404 without a map. |
| `GET /map/properties` | the open map's name in the game's map list: `map_name` (WorldInfo's mapName, a string label), `list_name` (what the list shows), `list_name_source` (`map.str`, `game`, `missing`, `file`), `start_positions`, `purple`, and every `world_info` value (key, type, value). 404 without a map. |
| `GET /map/strings` | the open map's map.str entries in file order: label, text, `game_label` (the game's string table has it too, and wins), `used_by`. |
| `GET /map/terrain` | the open map's terrain model (step 14): `height_map_version`, `blend_tile_version` (as read), `width`, `height` (samples, the border included), `border`, `boundaries` (playable areas in cells, the game uses the first), `lowest_height` / `highest_height` (world units), the table counts (`bitmap_tile_count`, `blend_tile_count`, `cliff_info_count`, `edge_tile_count`), `repaired_indices` (per-cell indices out of range, read as 0 like the engine), `texture_classes` / `edge_texture_classes` (Terrain.ini name, `first_tile`, `num_tiles`, `width`, `cells` whose base texture it is), `passability` (`stored_cliff_cells`: impassable bits, what the game uses; `rule_cliff_cells`: cliffs by the engine's rule from heights; `painted_cells`: where the two differ). 404 without a map. |
| `GET /map/terrain/at?x=<x>&y=<y>` | one point (world units from the playable area's corner): `cell_x`, `cell_y` (border included), `ground_height`, `texture_class` of the cell's base tile (step 18: `blend_texture_class`, `extra_blend_texture_class` laid over it, `restrict_construction` of the base class), `tile_index`, `blend_tile_index`, `extra_blend_tile_index`, `cliff_info_index`, `cliff` (the stored bit), `cliff_from_heights` (the rule), `cliff_texture_class` (step 19: the class whose texture is stretched over the cell, "" none), `playable`, `water` (step 15: the water area the point is in as the game finds it, `id`, `name`, `river`, `height`, `underwater`: the ground below it; `null` when no water area holds it). 404 `outside_map` outside the map, 400 without both numbers. |
| `GET /map/snapshot[?layers=water]` | the map as structure (step 15; step 18 adds the `textures` layer: per block the class most of its cells show, rows from the south, and a `legend` of key, name, cells, `restrict_construction`; step 19 adds the passability layer's `painted_cells`: cells whose stored bit is not the engine's rule; END-TERRAIN-EDITOR-DESIGN.md 4.4): `info` (name, `width`, `height`, `border` in samples, `playable` [x0, y0, x1, y1] world units, `lowest_height`, `highest_height`) and the layers asked for (all built ones without `layers`). Built so far: `water`: `areas` (id, name, river, height, points, `cells_under_water`: playable cells the pathfinder makes water because of it, a corner under it) and the map's `cells_under_water`. The design's other layers answer 400 `layer_not_built`. 404 without a map. |
| `GET /new_map` | what `map.new` starts with (step 16): WorldBuilder's New dialog's `width`, `height`, `border` (cells), `base_height` (world units), the default `texture`, `start_positions`, the Default Water's `water_height`, the number of `sides` a new map gets, `largest_side` (1024: the whole map with its border), `size_presets` (playable sides; the sheets offer those that fit the border), `transfer_limit`. 404 `no_game` before a game is open. |
| `GET /terrain/textures[?search=<text>]` | Terrain.ini's types (step 16), in its order: `name` (what `map.new` takes), `texture` (the TGA), `class` (WorldBuilder's palette group), `blend_edges`, `restrict_construction` (nothing can be built on it), `available` (the game has the image). `search`: name or class (no case). | Step 18 adds `tiles`, `tile_width` (WorldBuilder's count of 64-pixel tiles), `color` ("#rrggbb", the image's average, `null` until read), `help` (its "?") and `map_cells` (the open map's cells whose base texture it is). Since 05/12/2026: `fits` (the open map has it or could take it now) and `refused_by` (`source_tiles`, `texture_classes`, `atlas_space`, else `null`), and next to `textures` the open map's `usage` (`null` without a map): `atlas_percent` (the terrain texture's area its placed classes take, with padding), `atlas_slots` (of 31 x 31), `atlas_area` / `atlas_area_total` (pixels), `atlas_fits`, `source_tiles` (of 1024), `texture_classes` (of 256), `blend_tiles` (of 16192, slot 0 included), `closest_limit`, `closest_percent`.
| `GET /map/selection`, `GET /map/players` | the selected ids; the map's players and their teams (what `map.place` takes as owner). |
| `GET /map/scripts[?search=<text>]` | the open map's scripts (step 10): the map's hints, then each player (name, faction, role, hint, counts) with its groups and scripts (flags, counts; no lines). `search`: only the scripts whose name, comments or sentences have the text (no case), with their groups. |
| `GET /map/scripts/<id>` | one script (or group, `map_scripts` id) with its hints and its lines: `if` (OR blocks, each an array of AND-ed conditions), `then`, `else`; each line its type, internal name, template name, status, note, sentence and parts (`value` true for a parameter, with its type and what it stores). 404 when there is none. |
| `GET /map/triggers` | the open map's END triggers: categories, triggers (flags, counts, errors, purple, `failed` in the last test play, `run_order`: 0 runs first), variables, predefined variables (default, start value, purple), the checker's errors, and the last test play's runtime errors `run_errors` (trigger, subject, line path, line, column, length, frame, kind, message). |
| `GET /map/triggers/<name>` | one trigger (name percent encoded): its canonical text, its lines (kind, path, phrase, text, error, `run_error`) with their parts (argument path, type, text form), its errors with line and column, `failed` and its `run_errors`. 404 when there is none. |
| `GET /map/triggers.etg` | the whole set as `etg` text (`{"ok":true,"text":"etg 2\n..."}`). |
| `GET /triggers/functions[?search=<text>]` | the function table (id, kind, category, name, phrase, hint, `help` (the "?" of an engine term, "" for the rest), `parameters`: the list of parameter types, return type, the call with its default arguments). `search`: the functions whose id, name, category, phrase or hint has the text (no case; `game+time` finds "Every {0} seconds of game time"). Edits go through `POST /command` with the `triggers.*` commands. |
| `GET /map/polygons[?search=<text>]` | the open map's polygon triggers (step 12) in file order: id (the map's m_triggerID, what `polygon.*` takes), name, kind (`area`, `water`, `river`), the water and river flags, river start, layer, `added` / `changed` (purple), `point_count`, `points` ([x, y, z] whole world units). `search`: those whose name has the text (no case). Edits go through `POST /command` with the `polygon.*` commands. |
| `GET /map/polygons/<id>` | one polygon trigger by its id (404 when there is none). |
| `GET /map/cameos`, `GET /map/cameos/<image>` | the open map's `ModelCameo` images; one drawn as the game draws it: `width`, `height`, `model_pixels`, `models`, `warnings`, `png_base64` (07/12/2026, "Map objects" below). 404 `no_cameo` when there is none. |
| `GET /maps[?search=<text>]`, `GET /templates[?search=<text>]` | the map list; object templates (name, side, kind_of, model...). |
| `GET /` | this list. |

A command's answer, after its work: **200** `{"ok":true,"done":true,"object":<id of the object it
placed or changed>,"polygon_trigger":<id of the polygon trigger it made or changed>,"state":{...}}`; **400** `{"ok":false,"error":"error:no_map","note":"No map is
open"}` when the core refuses it at once (malformed, no map, unknown template: the codes of
`editor_core_c.h`); **409** `{"ok":false,"done":true,"error":"error:refused","note":"No such object"}`
when the editor refused it when it ran (an id or team the map does not have); **202**
`{"ok":true,"done":false,"state":{...}}` when it was accepted but not waited for (`wait=none`,
`timeout=0`) or the timeout came first: the work goes on, `GET /wait` or `GET /state` follow it.
"Work" is everything queued except the open map's models, which load in the background
(`wait=models` waits for them too). The `state` says how a `map.open` or `game.open` ended
(`map.state`/`status.state` `ready` or `error` with its `message`).

```bash
A=http://127.0.0.1:47800
curl -s $A/                                                     # the endpoints
curl -s -X POST $A/command --data-binary $'game.open\t/Users/me/GeneralsX/GeneralsZH\t/Users/me/GeneralsX/Generals'
curl -s "$A/maps?search=desert"
curl -s -X POST $A/command --data-binary $'map.open\tmaps/tournament desert/tournament desert.map'
curl -s $A/map/players                                          # teams for map.place
curl -s -X POST $A/command --data-binary $'map.place\tAmericaTankCrusader\t1500\t1700\t0.785\tteamSkirmishAmerica'
curl -s "$A/map/objects?template=AmericaTankCrusader"
curl -s -X POST $A/command --data-binary $'map.move\t785\t1520\t1700'
curl -s -X POST $A/command --data-binary $'selection.set\t785,786'
curl -s -X POST $A/command --data-binary $'map.save\t/Users/me/Desktop/test.map'
curl -s -X POST "$A/command?wait=none" --data-binary $'map.open\tmaps/gla07/gla07.map'   # 202 at once
curl -s "$A/wait?until=models&timeout=120000"                   # then wait for it and its models
# polygon triggers (step 12): an area from coordinates, its points back, a rename, the layer shown
curl -s -X POST $A/command --data-binary $'polygon.create\tStrait\t1200,1400;1600,1400;1600,1700;1200,1700'
curl -s "$A/map/polygons?search=strait"
curl -s -X POST $A/command --data-binary $'polygon.rename\t12\tHormuz'
curl -s -X POST $A/command --data-binary $'polygon.show\t1'
# a whole trigger in one command: its line breaks written \n (in bash's $'...' that is \\n), a name
# with a backslash written \\ (\\\\ in $'...')
curl -s -X POST $A/command --data-binary $'triggers.add\t\tStrait deaths'
curl -s -X POST $A/command --data-binary $'triggers.set_text\tStrait deaths\ttrigger "Strait deaths" {\\n  events {\\n    object.did_die()\\n  }\\n  conditions {\\n    area.contains(area("Hormuz"), event.object())\\n  }\\n  actions {\\n    // counted later\\n  }\\n}\\n'
curl -s "$A/map/triggers/Strait%20deaths"                       # its lines, read back
curl -s -X POST $A/command --data-binary $'triggers.add\t\tBack\\\\slash'   # the trigger "Back\slash"
```

From a file, a script escapes the text first, e.g. `text="$(sed -e 's/\\/\\\\/g' trigger.etg | awk '{printf "%s\\n", $0}')"`
then `curl ... --data-binary "$(printf 'triggers.set_text\t%s\t%s' "Strait deaths" "$text")"` (`printf` reads escapes only
in its format, not in a `%s` argument).

Checked (28.11.2026): core tests 71 test cases on macOS (2201 assertions) and with MSVC x64 in the
Windows 11 ARM64 VM (2202); the loopback test 200 runs in a row without a failure. The macOS app in
the gui-sandbox VM, started with `END_EDITOR_AGENT=1` in the Objects mode and driven only with curl:
`game.open`, `map.open` of Tournament Desert answered after 0.30–0.32 s while a `GET /state` sent
meanwhile got "loading, Terrain 36 of 99" in 21–26 ms, three `map.place` (objects 785–787, 4–26 ms
each), `selection.set`, a 409 and a 400; the window switched to Maps and showed the map with the three
selected tanks. Windows: `end-editor-cli --serve` in the VM driven with PowerShell: `map.open` answered
after 1.9 s, `map.place` and reading the object back, 409 and 400, `GET /wait?until=models`. Not
checked: the Windows app's window with the server on (its 20 ms timer is built, not run).

`$'...'` is bash's quoting with `\t` for the tab between a command's arguments (PowerShell:
`` "map.undo" `` or ``"map.move`t785`t1520`t1700"`` with `Invoke-RestMethod -Method Post -Body`).

## What works (step 1)

- List of all object templates (units, buildings, props...) with side, editor sorting,
  buildable status, model and KindOf; search and filter by side.
- `ObjectReskin` and `ChildObject` inherit missing fields from their parents.
- Loose `Data/INI/Object` files win over archived ones; among archives the first in name
  order wins.

## What works (step 2)

- Preview of the selected object's model (Metal): textures (DDS DXT1/3/5, TGA), the bone
  hierarchy, every animation of its skeleton, play/pause, orbit and zoom.
- Drawn like the game: shader blend modes (solid, alpha test, glow, see-through), player
  color ("ZHC" textures, "HOUSECOLOR" meshes), muzzle flashes and `HideSubObject` parts hidden
  while idle (a checkbox shows them).
- 997 of 1020 object models load; the others have no file or no meshes in the game either.
- "Export GIF": one cycle of the selected animation (every frame, real timing, looping) from
  the current camera, square 800×800 or 16:9 1280×720, drawn at 2× and scaled down.

Not yet: condition states (damaged models, the INI's animation per state), the INI's texture
replacements, particle effects, LODs other than the most detailed one.

## What works (step 3)

- "Maps" mode (toolbar): every map of the game's archives (MapsZH.big, base maps.big) and loose
  `Maps` folders, with search; "Open Map File…" for any other .map.
- The core reads .map files itself: RefPack ("EAR") and zlib ("ZL") unpacking, the DataChunk
  table of contents and nested chunks, HeightMapData, BlendTileData, WorldInfo, SidesList
  (players, teams), ObjectsList, PolygonTriggers and GlobalLighting. All 171 maps of the Zero
  Hour and base archives open with no warnings, and every chunk read is read to its last byte.
- Terrain: the height map as a mesh in 32×32-cell chunks, with the map's texture classes
  (Terrain.ini; names missing from Zero Hour's copy are taken from the base game's) packed into
  one atlas; each cell shows its quarter tile, blend layers and 3-way blends with the engine's
  per-corner weights and diagonal flips, cliff cells with their stretched UVs. Lit with the
  map's terrain light for its time of day; the border outside the playable area is darker.
- Water areas and rivers (water polygon triggers) as flat see-through surfaces with Water.ini's
  standing water texture and color.
- Objects: templates resolved against the INI (W3DTreeDraw's `ModelName` too), drawn with their
  models in the bind pose, instanced, turned by their angle, standing on the ground plus their
  height offset, in their owner's player color. A start waypoint (`Player_<n>_Start`) has a
  "Start n" label over it (with the Markers), drawn in the map's own frames so it follows the camera
  exactly; start position n has one color of eight (`startPositionColor`, written by the core into
  `map_objects.color` and `map_players.color`): its label, its waypoint and the objects it owns. Models load after the map shows, a slice per
  update. Waypoints, road and bridge points, sounds and objects without a model are markers.
- Camera: drag pans, ⌥-drag (or ⌘-drag) turns and tilts, scroll or pinch zooms, the rotate
  gesture turns. A click selects the nearest object under the cursor (box test in its own
  space); the inspector shows template, kind, position, angle, owner, model and every property.

Simplified: blending interpolates the corner weights across each triangle (the engine's
non-shader path) and skips custom blend edge textures; the triangle diagonal of plain cells
follows the smaller height step; standing water is one flat color and opacity (no depth fade,
reflections or waves); objects stand still (no animations, condition states or the INI's
texture replacements, so environment-mapped glass shows its reflection texture); roads, bridges,
scorch marks, lights, the sky and shadows are not drawn; passability, scripts and build lists
are not read.

## What works (step 4)

- Smooth map view and lists. Two causes of lag, measured with `--perf` in the gui-sandbox VM
  (Tournament Desert, 784 objects): the client re-published the map's model count on every
  100 ms tick, so every view re-rendered and laid out 10 times a second (~400 ms/s of
  main-thread CPU while idle); and the map view drew every vsync although nothing moved, each
  frame waiting on the main thread for a drawable, which starved list scrolling next to it.
  Now the model changes only when the store does, `EditorModel` is `@Observable` (a view
  updates only for what it reads) and the map view skips frames that would look the same.
  Missed vsyncs in 4 s (median of 3 runs before, 9 after; the VM shares a busy host, so single
  runs vary): dragging the map 66 → 2 (46–48 fps → 59–60), scrolling the map list 97 → 3, the
  object table 133 → 7. Main-thread CPU (not skewed by the host's load): idle 396–413 →
  20–52 ms/s, dragging 399–427 → 57–73, map list 550–606 → 259–337, object table 716–741 →
  311–406.
- Placing objects: a right click (or ⌃-click) on the terrain places the chosen object template
  at that ground point, on the terrain, with the placement bar's angle (Stepper, 15° steps) and
  owner (a player of the map's SidesList; its default team becomes `originalOwner`; neutral
  first). On a multiplayer map (two or more `Player_<N>_Start` waypoints) the owner can also be a
  start position, "Start 1", "Start 2"…: `originalOwner` is `teamStart<N>`, and GeneralsX's engine
  gives the object to whoever starts at start position N, or leaves it out when nobody starts
  there (`Core/GameEngine/Include/Common/StartPositionOwner.h`; the original game does not know
  these owners). Such an object can also be for one side: the inspector's For side (the property
  `objectForSide`, a PlayerTemplate Side such as `America`; `selection.property\tobjectForSide\tstring\t<side>`,
  `selection.unset\tobjectForSide` for every side; another type is refused) makes the game create it only when the
  player who starts there is of that side (`Core/GameEngine/Include/Common/StartPositionSideRule.h`), so a start
  position can hold one variant of a base per side, drawn over each other. The Side pop-up under the map
  (`view.side[\t<side>]`, kept by the core, `side_shown` in the state) shows only the objects for one side and those for
  every side: the others are `hidden` in `map_objects` (and in `GET /map/objects`), not drawn, not picked, and nothing
  selects them. The template comes from the bar's searchable list or the object selected in the
  Objects mode. Placed objects show at once with their model (loaded like the map's) and are
  selected; they get MapObject's default properties and a uniqueID like WorldBuilder's.
- Editing: a press on the selected object drags it over the ground (one move when released,
  also when another object is in front of it); `[` / `]` turn it by 15° (`{` / `}` by 1°), the
  inspector's Angle field and stepper set it; Delete removes it. Undo and redo (⌘Z, ⇧⌘Z,
  buttons in the placement bar) cover place, move, turn and delete; a text field being edited
  keeps its own undo.
- Saving: File > Save Map As… (⇧⌘S) writes the map with its edits, by default as
  `~/Library/Application Support/GeneralsX/GeneralsZH/Maps/<name>/<name>.map` (since 02/12/2026
  `<name>.endmap`, below; GlobalData's user
  data path on macOS plus MapCache's `Maps`, the folder the game scans for user maps; base
  Generals: `…/GeneralsX/Generals/Maps`). That folder is listed in the map list. The core never
  writes inside the game folders, so files in `.big` archives are never touched.
- END maps (`.endmap`, `docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md` 7): one SQLite file with the
  map's chunks (the same bytes the `.map` save writes), map.ini, solo.ini, its strings, the preview,
  readme.txt and assetusage.txt, written through the EA map converter of
  `Core/Libraries/Source/EndMap`. `map.open` reads an `.endmap` (refused with the reason when it is
  not one this build reads) into the same model; the user Maps folder lists both kinds. The game
  loads END maps from phase 2b on, and Play writes its test copy as an `.endmap`.
- **Save always writes an END map** (02/12/2026, the owner: like Word saves an old `.doc` as a
  `.docx`). EA `.map` files (the game's archives, the user Maps folder, any file) are opened, never
  written: `map.save <file>` takes only a name ending in `.endmap` (any other is refused at once,
  `error:bad_argument` "map.save writes an END map: the file name ends in .endmap…", the agent server
  answers 400), `map.save_as <name>` writes `<user Maps>/<name>/<name>.endmap`, and the save panels
  offer only `.endmap`. One way to save under a name: `map.save_as_end` is gone (folded into
  `map.save_as`). An opened `.endmap` (not in the game folders) is the map's saved file, so Save
  (Windows Ctrl+S) writes over it; an opened EA map has none, so Save is Save As with its name,
  `<name>.endmap`, next to nothing else (no `.map`, `.tga`, map.ini or map.str is written). The EA
  `.map` writer stays in the core (`MapDocument::save`): it makes the `.endmap`'s `map_chunks`, and the
  byte-for-byte checks read those chunks back (`--roundtrip-maps`, `--edit-maps`, the core tests'
  `endMapChunks`).
- The file: every chunk but ObjectsList is copied byte for byte, and so is every object that
  was not changed (also those the engine drops and chunks of other kinds inside ObjectsList); a
  move or a turn rewrites only the position and angle inside its chunk; placed objects are
  Object version 3 chunks; names they need are appended to the table of contents. Maps are
  written uncompressed (the game reads both). Checked: all 150 maps of the Zero Hour and base
  archives save unchanged byte for byte (`--roundtrip-maps`), and all 150 are edited (move,
  turn, delete, place, undo, redo), saved and read back as expected (`--edit-maps`). In the VM
  the game (END, `-headless`) read a saved Tournament Desert with a placed tank into its
  user map cache as a 2-player multiplayer map with its start, tech and supply positions.

Not yet: moving or turning several objects at once, copy and paste, editing an object's
properties or owner after placing it, objects' height above the ground (moves keep it), placing
waypoints, roads and bridges (only object templates are offered; existing ones can be moved and
keep their flags), a map preview image for the game's map list. The release game has no `-file` option (it is
debug-only), so a saved map was not started in a game here.

## What works (step 5)

- The editing state moved into the core (`MapEditor`, `core/src/map_editor.h`), covered by core
  tests that drive whole user flows through the C ABI and read the store like the client
  (`core/tests/map_flow_tests.cpp`): e.g. no object chosen → `map.click_right x y` → the store's
  `map_editor` says picker and pending → `placement.template X` → the object is at x, y and
  selected. The client keeps no state of its own: tool, template, owner, angle, the waiting right
  click, the road start, selection, gesture, clipboard and the note all come from the store. A
  note stays until the next note or change of the map, so no store read can wipe it.
- Multi-selection: a click selects, ⇧-click adds or removes, ⇧-drag draws a rubber band that
  adds what is inside, a click on empty ground clears, ⌘A selects all. Dragging any selected
  object moves the whole selection; `[` `]` (`{` `}`) turn it about its middle; Delete removes
  it; each is one undo step. Esc cancels a drag or a started road.
- ⌘C, ⌘V (at the cursor, or the map's middle when the cursor is off the map, keeping the
  layout), ⌘D (next to the original). Like WorldBuilder, a road end copies its segment and
  waypoints are not copied; pasted objects get new uniqueIDs.
- Inspector for one or several objects: angle, height above the ground (moves keep it), owner
  (a player's team; the color follows), name, script, health %, the usual flags (enabled,
  indestructible, unsellable, powered, targetable, recruitable), and every property of the
  dictionary: edit, add (bool/int/real/string/unicode), remove.
- Tools in the placement bar: Object, Waypoint (a right click places "Waypoint <n>" with the
  next waypointID, linked from the selected waypoint, so clicks build a path; a right click on
  another waypoint links or unlinks it; "Link Waypoints" for two selected), Road and Bridge (a
  Roads.ini type; two right clicks place the segment's POINT1 and POINT2 objects like
  WorldBuilder's road tool). Links and segments are drawn as lines; deleting a waypoint takes its
  links, deleting a road end its segment.
- Save Map As (now a sheet on the window) also writes the preview the game's map lists show: `<name>.tga` next to the map,
  32-bit, in the shipped previews' layout, like WorldBuilder's (`MapPreview.cpp`: each tile's average color made lighter
  or darker by height, water areas blue). Since 16/12/2026 (an END map's `preview.tga`) 512×512 instead of WorldBuilder's
  128×128 with 3×3 averaging, which the game's map dialog showed blurred: heights and colors interpolated between the
  samples, slopes lit from the north-west, no blur (`map_preview.h`).
- A map's author and description for the game's map dialog are two of its strings, `MAP:Author` and `MAP:Description`
  (`end_map::MapStringLabels`; `map.str.set MAP:Description <text>`, a `\n` starts a new line).
- The file: objects given properties (or a height while they are an older version) are written
  again as Object version 3; a height change of a version 3 object rewrites only its z; moves and
  turns patch in place; WaypointsList is rewritten only when links changed (appended when the
  map had none). Unchanged objects and chunks stay byte for byte, and the table of contents gets
  only the added names the file still uses, so undoing every edit saves the original bytes.
  Checked over all 150 maps: `--roundtrip-maps` (saved unchanged, byte for byte) and
  `--edit-maps` (now also raising and editing an object, pasting it, a waypoint path and a road,
  and the preview's size).

Checked in the gui-sandbox VM: `--ui-check` on Tournament Desert, 50 checks passed (owners are
covered by the core tests; the save panel itself is not tested).

Not yet: waypoint path labels and bidirectional flags are only editable as plain properties; road corner
types (angled, tight) and joining a new road to an existing end; landmark bridges (single
objects); the preview is not drawn from the models or roads. A saved map was not started in a
game here.

## What works (step 6)

- **Play** (toolbar ▶, ⌘R, Map > Play Map), like the World Editor's Test Map: the core writes the
  open map with its unsaved edits to a test copy in the game's user Maps folder,
  `Maps/__EditorTest/__EditorTest.endmap` (an END map file, written like Save as END map: the map,
  its map.ini and strings and the preview in one file, which is how the game reads every map; a
  test copy of an older editor, the `.map` with its `.tga`, `map.ini` and `map.str`, is removed; the
  user's own file and its "Edited" state are not touched, the copy is not listed among the user's
  maps), and starts the game app on it:
  `<app>/Contents/MacOS/run.sh -testMap <copy> -testMapFaction <f> -testMapAI <n>
  -testMapAIDifficulty <easy|medium|hard> -testMapStart <n>`, with the editor's game folders as
  `CNC_GENERALS_ZH_PATH` / `CNC_GENERALS_PATH` and `GENERALSX_USER_DATA_DIR` = the folder whose
  `Maps` has the copy. The game runs on its own (own session; its output goes to `play.log` next to
  the store, which the core follows for the END trigger runtime errors, "Test play errors" in step 11);
  the `play` row says running / exited (exit code) / error. Play again closes the game
  the last Play started (its whole process group: `run.sh` runs the game as its child; killed when it
  does not quit within 3 s); Map > Stop Game closes it.
- **Play Settings** (toolbar ⚙): faction (`PlayerTemplate.ini`'s playable factions, or Random),
  color (`Multiplayer.ini`'s `MultiplayerColor` entries, or Random; `-testMapColor` gets the
  game's index, their order in the file: Zero Hour has Gold, Red, Blue, Green, Orange, SkyBlue,
  Purple, Pink = 0..7), start position (1–8 or random), AI opponents (0–7) and difficulty, the game app (Choose…,
  Default = `/Applications/END.app` on macOS, the game from master that
  `scripts/tooling/update-end-apps-macos.sh` keeps current; `~/GeneralsX/Apps/GeneralsX.app` for the
  base game; on Windows `~\GeneralsX\Apps\GeneralsXZH\END.exe`). The defaults
  (FactionAmerica at position 1 against one medium AI) need no setup; the settings are stored by the
  core and kept across sessions.
- **The game** (`Core/GameEngine/Source/Common/TestMap.cpp`, release builds, Zero Hour and the base
  game): `-testMap <map>` skips the intro, the shell map and the main menu and starts the map once
  the client runs. A map with two or more start positions is a skirmish built from the options (the
  local player at the start position, the AI opponents capped at the free positions, the default
  cash, random colors and AI factions); any other map is started as a mission, like the debug-only
  `-file`. The map's cache entry is read again first (the game's map cache compares only file sizes,
  so a map saved over with a moved start waypoint kept its old start positions). `-testMapSeed` fixes
  the random seed. With `-headless` it runs `-testMapFrames` logic frames (default 300), prints one
  `TEST_MAP ok|error frames=… mode=skirmish|single_player players=… loaded_objects=… objects=…
  local_objects=… local_faction=…` line and exits 0 only when the map started, ran every frame and
  (skirmish) the local player owns objects. It is a second instance, so it starts while the game runs.
- **Save Map As** is an in-app sheet: a name (`map.save_as <name>` → `<user Maps>/<name>/<name>.map`
  and its 128×128 `.tga`; since 02/12/2026 one `<name>.endmap` with the preview inside), Save, Cancel, Replace when another map has that name (the core refuses
  until asked again with `replace`; `map.save_conflict` names the file), Other Location… for the
  system panel (any path, never into the game folders).
- The map view: a trackpad two-finger swipe pans, ⌘ + swipe, a mouse wheel or pinch zooms (merged
  from master); W3D environment-map passes are skipped in the preview (merged from master).

Checked (27.11.2026, on this Mac unless said otherwise):
- Core: `ctest` — 47 test cases, 1193 assertions, all pass (new: Play with a stand-in game app that
  records its arguments and environment, Play again, a game that ignores SIGTERM and runs its work in
  a child, Play settings and their persistence, Save Map As a name and the replace question).
- Game: `scripts/qa/editor/run-play-smoke-macos.sh` with the rebuilt GeneralsXZH — all 150 maps of
  the archives saved by the editor untouched and edited (an object moved, one turned, three
  AmericaTankCrusader placed, a path of three waypoints, a road segment) loaded and ran 300 frames
  headless with exit code 0: 150 of 150 passed (64 as skirmishes, 86 as missions), and every edited
  copy loaded exactly 3 objects more than its untouched copy; 300 runs in about 14 minutes.
- Replays with the rebuilt game: `scripts/qa/replays/run-replay-tests-macos.sh` — 3 of 3 pass
  (110, 155 and 220 CRC compares, all equal). The base game (`g_generals`) builds.
- gui-sandbox VM: `--ui-check` on Tournament Desert: the last two runs passed all 163 checks (the
  process is not trusted for accessibility; no permission was needed). Earlier runs found timing
  flakes (a click while the inspector column was still animating, a popover toggled closed); the
  check now waits for the layout and the controls instead of fixed delays. Play started the game in the VM (full
  screen, its Options.ini), which printed `TEST_MAP start map='…/maps/__editortest/__editortest.map'
  mode=skirmish positions=2 faction=FactionChina start=2 …` and created its swap chain: it went past
  its intro straight into the map. Nobody looked at the game's picture there; the check reads the
  process, its arguments and its log. After the check no game process was left.

Not done: Play on Windows and Linux (the core starts processes with posix_spawn; Windows reports
"not supported yet"); an option to start the game windowed (it uses its Options.ini); the map cache
problem above is fixed only for `-testMap` — the game's own map lists can still show stale start
positions for a user map saved over with the same size.

Next: terrain editing.

## What works (step 7: the Windows client)

- `windows/EndEditor` (WPF, .NET 8, x64): the Objects mode (sides, table, search, sorting,
  details, model preview with animations), the Maps mode (list with search, the 3D map: terrain,
  water, models, markers, links, start labels and colors, selection boxes, rubber band), the camera
  (drag pans, Alt-drag turns, the wheel zooms at the cursor), Models / Markers / Water, every edit of
  the macOS client (select, Shift-click, band, move, place with the picker, waypoints, roads,
  bridges, Delete, `[ ] { }`, Ctrl+C/V/D/A/Z/Y, the inspector with Start N owners and properties),
  Save (Ctrl+S, over the saved file), Save Map As (Ctrl+Shift+S, Replace, Other Location…), Play
  (Ctrl+R) and Play Settings, Stop Game. Ctrl is sent to the core as `cmd`.
- The core starts the game on Windows (`game_launch.cpp`: CreateProcessW, a Job object, WM_CLOSE,
  then the whole job ended), is a DLL with only the C ABI exported, and builds zlib where the system
  has none.
- `END Editor.exe --map-snapshot <zh> <base> <map> <out.png> [--top] [--size WxH]` and
  `END Editor.exe --ui-check <zh> <base> <map> <template> <save name> <game exe> <out.txt>` as on the
  Mac; the check drives the window through UI Automation and posted window messages (needs a desktop
  session) and also takes the core's stand-in game (`end_editor_fake_game.exe` with a `fake.cfg`
  next to it) where there is no Windows game build.

Checked (28.11.2026): core tests with MSVC x64 — 66 test cases, 1929 assertions pass (on an x64 PC
and in a Windows 11 ARM64 VM under x64 emulation); macOS 66 / 1928. Round trip on Windows with the
Steam data: 150 of 150 maps byte for byte, `--edit-maps` 150 of 150. `--ui-check` on Tournament
Desert in the ARM64 VM (Parallels D3D11): 150 ok, 0 FAIL, twice; Play there ran the stand-in game
(no Windows game build in that VM), the arguments checked. On the x64 PC the GeneralsXZH build of
master with `-testMap` was found but not started from the editor.

Not yet on Windows: Export GIF, the `--perf` harness, a trackpad's two-finger pan and pinch (the
wheel zooms); leaving the window straight from the map keeps the last map point for Ctrl+V.

## What works (step 8: loading without stopping the UI)

- Choosing a map or an object no longer stops the window. Measured before (the core's work ran in
  the client's tick on the UI thread; `end_editor_update` timed through the C ABI on a fresh store):
  on the Mac (M-series) a map stopped it for 0.37–0.54 s (GLA07), 0.42–0.57 s (MD_GLA04_INTRO),
  0.16 s (Tournament Desert), the first model with animations (AVSGunship) for 0.42–0.63 s; in the
  Windows 11 ARM64 VM (the x64 app emulated, the game data on the Mac's shared folder) 2.28 s, 2.52 s,
  1.08 s and 5.31 s. Of a map's time on the Mac reading and parsing took 5 ms and building its scene
  30–60 ms; the rest was the store: about 45 MB of blobs (terrain chunks, atlas, textures) and 48,000
  property rows written in one transaction (~230 ms) and its commit (130–290 ms). The model's time
  was the index of every animation file of the game (8,894 headers read, one archive open per read).
- The core works in slices (`end_editor_update`, about 40 ms and at most 4 MB per update):
  `map.open` reads and builds the map in its first update and writes it in the next ones; the map
  row says "loading" with `progress` (0..1) and what it writes ("Terrain 120 of 252", "Objects 1200
  of 3623") without a new revision; a newer `map.open` or `game.open` drops the map being opened, a
  `model.open` or `model.animation` sent meanwhile goes first, edits and saves wait for it. The
  map's models load after it in slices limited the same way. Longest update now (on the core's
  thread, see below): GLA07 62 ms, MD_GLA04_INTRO 100 ms on the Mac, 247 ms and 431 ms in the
  Windows VM (the first update: reading, parsing and building the scene).
- Both clients call the core only from a thread of their own (`macos/CoreQueue.swift`,
  `windows/EndEditor/Core/CoreQueue.cs`), which also reads the store; the UI thread gets what changed
  and draws. While the core has work its thread runs update after update (the UI reads at most 10
  times a second). The map view uploads a new map's terrain, atlas and the models' buffers and
  textures off the UI thread too (Metal and the D3D11 device take them from any thread; on Windows
  the mipmaps are made on the CPU there) and draws the map once they are there.
- A map being opened shows its name, a progress bar and what is being written; the model preview
  shows "Loading <model>…" with a spinner (the core cannot say how far a single model is). Another
  map or object chosen meanwhile is the one shown at the end: the client shows only the results of
  the last one it asked for, the core drops the work that is no longer needed.
- A drag keeps its moves until the core has answered the press (its gesture decides whether the
  camera pans, turns or nothing moves); a release waits for it too.
- Cheap wins on the way: each .big archive is opened once (a read was an open, seek and read; on
  Windows every open goes through the antivirus, on a network share to the server), a map's object
  properties are inserted with one prepared statement per object, and opening a map no longer
  deletes the properties of objects it has not written yet. The whole work is shorter too (Windows
  VM, update after update): GLA07 2.95 → 1.44 s, MD_GLA04_INTRO 3.89 → 2.04 s, Tournament Desert
  1.43 → 0.65 s, AVSGunship (the animation index) 5.31 → 0.81 s.
- Measured after, by the UI checks (the longest time the UI thread did not run a 10 ms timer while
  a big map loaded and another one was chosen, and while a model loaded and another object was
  chosen): Mac (gui-sandbox VM) 57–81 ms for the maps, 64–67 ms for the models (183–235 ms when the
  check selected the rows while the detail pane laid itself out for them); Windows VM 236–481 ms for
  the maps (the D3D11 view building its batches for a new map and .NET collections, x64 emulated),
  105–197 ms for the models. The core work these checks run stopped the UI thread for 2.3–5.3 s
  before. The checks fail above 250 ms (Mac maps), 400 ms (Mac models), 750 ms and 500 ms (Windows).

Checked (28.11.2026): core tests 67 test cases on macOS (1969 assertions) and with MSVC x64 in the
Windows 11 ARM64 VM (1970); `--ui-check` in the gui-sandbox VM 197 ok, 0 FAIL; in the Windows VM
161 ok, 0 FAIL (Tournament Desert, the heavy maps MD_GLA04_INTRO and MD_GLA04_Sound).

## What works (step 9: the map's own objects, map.ini and map.str)

A map can have objects of its own and change the game's objects for itself, edited with the mouse in
the Objects mode while the map is open. The game reads a map's `map.ini` over its own INI before the
map starts (`GameLogic.cpp`, `INI_LOAD_CREATE_OVERRIDES`) and its `map.str` for strings its string
table lacks, and multiplayer sends both with the map (`FileTransfer.cpp`); the editor writes them next
to the map when it saves an EA map (Play's test copy, an `.endmap`, holds them inside).

**The owner's scenario** (a red, double-size Colonel Burton, only on this map, built in the US
barracks):

1. Maps mode: open the map (or Open Map File…). Switch to Objects (toolbar).
2. Search `AmericaInfantryColonelBurton`, click its row. Under "This map: <map>" click **Copy to This
   Map…**, type a name (`AmericaInfantryColonelBurtonRed`), **Copy**. The copy is selected; the table
   marks it "Map copy", the sidebar's "This map" lists the map's objects.
3. In its fields (Return or leaving a field applies it): Name in game `Red Burton`, Scale `2`, Color
   tint R 1 / G 0.3 / B 0.3 (sliders or the fields; the swatch shows it, No Tint resets), Cost `3000`,
   the PRIMARY and SECONDARY damage doubled (250 and 500; each becomes the map's own copy of the
   weapon, marked "Map"). The preview draws it scaled over a ground grid of 10 game units and tinted.
4. Command set: click an empty button (slot 3) → **Ability from Another Object…** → search
   `GLAInfantryJarmenKell`, click it, click its "Sniper attack" button
   (`Command_GLAInfantryJarmenKellSnipeVehicleAttack`). The copy gets Jarmen's vehicle sniper rifle in
   its free TERTIARY slot (with Jarmen's AutoChooseSources) and a copy of the button that fires TERTIARY.
5. Search `AmericaBarracks`, click it (its game values are shown read-only, its command set too),
   **Edit for This Map**; under its command set **+ Add Button** → **Build Unit…** → the copy: the build
   button (made from Burton's) goes into the next free slot (5), like Warcraft III's "Units Trained" +.
   (Or click an empty slot → Build Unit… to choose the slot.)
6. File > Save Map As… (or Save). Play (⌘R): the game starts the map; with the barracks and a strategy
   center (Burton's prerequisites) the copy is in the barracks' buttons.

**Every object's details** show its values as the game has them, read-only, with or without a map open:
name in game, scale, tint, cost, build time, health, armor, weapons with their damage, and the command
set as the control bar has it (e.g. ChinaCommandCenter: slot 1 the dozer, 9 the radar upgrade). Changing
them for a map goes through Copy to This Map / Edit for This Map.

**The command set's "+"** (**+ Add Button** under the slot grid of a map object): **Build Unit…** (an
object: its build button), **Ability from Another Object…** (an object, then one of its buttons, with
what it needs) or **Command Button…** (any button of the game or the map, as it is), always into the next
free slot (1–12 first, buildings keep 13 and 14 for the rally point and Sell; then 13–14). Refused with a
note when the set has that already ("AmericaBarracks builds … already (slot 5)") or all 14 slots are
taken. The grid stays: a click on a slot gives its menu.

**Purple** (Warcraft III's object editor): with a map open, the object table shows the map's objects
(copies, changed game objects, its own) in purple, and the badges too; in a map object's details the
labels and values of the fields this map changes are purple (`objects.map_changed`: compared with the
game's object for an override, with the original as on this map for a copy), the weapons that are the
map's copies, and the command set slots that differ (`objects.changed_slots`). A field set back to its
original's value is not purple again.

Other actions: a slot's Move Left / Move Right / Empty Slot, Armor, Health, Build time; **Delete from
Map** (a copy or the map's own object; refused while objects of it are on the map), **Revert to Game**
(a game object back as the game has it, its command set too). The "map.ini and map.str" disclosure
shows both files as they will be written, the problems below each object and the file's.

**How the core keeps the layer** (`core/src/ini_text.h`, `map_strings.h`, `map_layer.h`,
`game_catalog.h`, `editor_core_layer.cpp`):

- The files are kept line for line, never regenerated: `ini::Document` (every line with its kind,
  depth, text and line end, classified like the engine's INI reader: a keyword and its value, `;` and
  `//` comments, `End` in any case, which keywords open a block per block type) and `MapStrings`
  (entries and the text between them). An unchanged file renders back byte for byte; an edit rewrites
  only its lines (a changed field keeps its indentation, its column alignment and its comment); blocks
  the editor does not know stay as written. Checked over every map.ini and map.str of the game's maps
  (`end-editor-cli --roundtrip-map-ini`: 93 files, all byte for byte).
- What the objects are is worked out again after every edit, block by block in file order, the way the
  game applies them: one `ObjectFieldReader` reads an object's lines for the game data and for
  map.ini alike (in an override the first WeaponSet/ArmorSet replaces the copied ones, a Draw module
  the model, `KindOf = +X -Y` changes bits). Command buttons, command sets and weapons of the game are
  read once (`GameCatalog`, with the string table `generals.csf` for the names the game shows).
- How a change is written, copy-on-write:
  - **Copy**: `ObjectReskin <new> <original>` (the game copies the whole template, all modules and
    sets) and an `Object <new>` block with the changes. Reskins go before every Object block (a reskin
    of an object an earlier block of the same map.ini overrides loses its own settings). In the game a
    reskin counts as the same kind as its original (a hero's limit of one is shared, a double click
    selects both).
  - **Edit for this map**: `Object <name>` with only the changed fields (the game copies the object
    first). Modules can only go in through `AddModule` / `ReplaceModule <tag>` in map.ini, so a
    changed health is a `ReplaceModule <body tag>` with a copy of the Body under `<tag>_Map`.
  - Weapon sets and armor sets: the object's sets are copied into its block on the first change (the
    first set in an override replaces all copied ones). Damage: a map copy of the weapon,
    `Weapon <weapon>_<object>`, named in the set.
  - Command sets: a map object gets a set of its own (`<object>CommandSet`) on its first button
    change; a game object's set is changed in place for this map (`CommandSet <its set>` with only
    the slots that differ); emptying a slot the game fills is not possible in map.ini, so then the
    object gets a set of its own too.
  - Ability from another object: FIRE_WEAPON brings the weapon into a free slot (and a copy of the
    button for that slot, `<button>_<SLOT>`, when it differs); a special power brings the source's
    modules that grant it (`AddModule`, tags `<tag>_<source>`); other buttons go as they are.
  - Build button: the unit's own if it has one, else a copy of its original's with `Object` changed
    (`Command_Construct<unit>`), else a plain one (UNIT_BUILD, DOZER_CONSTRUCT for structures).
  - Display names: `DisplayName = MAP:<object>` and the entry in map.str (labels must be new: the
    game looks in map.str only for labels its string table lacks).
  - New blocks go where the game reads them in time: weapons and other blocks, then ObjectReskin, then
    Object, then CommandButton, then CommandSet (the game looks a weapon, an object or a button up when
    it reads the line that names it). Delete and Revert remove what was made for the object (its build
    buttons and their slots, weapon copies, its own set, its map.str label).
- **Validation notes** (`layer_notes`): unknown block types and Ends outside a block (the game stops
  reading map.ini there), blocks without End, modules outside AddModule/ReplaceModule, ObjectReskin
  of an object that is not defined before it, a reskin after an override of its original, missing
  weapons, command sets and buttons, buttons that build an object not defined before them, slots
  15–18 (the control bar shows 14), FIRE_WEAPON buttons whose slot has no weapon, non-Latin text in
  a map.str without the UTF-8 byte order mark (the game reads such a file as Latin-1; a map.str that
  is all ASCII gets the mark when the editor puts other letters into it, and is then UTF-8).
- **Commands** (`mapobj.*`, parsed once into `commands::LayerEdit`, a variant of one struct each):
  `mapobj.copy\t<original>\t<new name>`, `mapobj.override\t<name>`, `mapobj.delete\t<name>`,
  `mapobj.revert\t<name>`, `mapobj.set\t<name>\t<display_name|scale|build_cost|build_time|max_health|
  armor>\t<value>`, `mapobj.tint\t<name>\t<r>\t<g>\t<b>`, `mapobj.damage\t<name>\t<PRIMARY|SECONDARY|
  TERTIARY>\t<damage>`, `mapobj.button\t<name>\t<slot>[\t<button>]`, `mapobj.swap\t<name>\t<slot>\t
  <slot>`, `mapobj.ability\t<name>\t<source>\t<button>[\t<slot>]`, `mapobj.build\t<building>\t<unit>
  [\t<slot>]`, and the command set's "+": `mapobj.train\t<object>\t<unit>` (the unit's build button),
  `mapobj.add\t<object>\t<button>` (any button), each into the next free slot. The agent server's `GET /map/layer` answers the layer as JSON.
  `mapobj.cameo\t<name>[\t<yaw>\t<pitch>\t<zoom>\t<Water|Ground|None>]` (07/12/2026): the object's button image and
  portrait drawn from its own models by each player's game (END-SHIPYARD-DESIGN.md 11): two `ModelCameo` blocks,
  `<name>Button` (60 x 48) and `<name>Portrait` (120 x 96), of its Draw modules' models with their `Offset` and
  `ModelScale` (divided by the object's Scale: a picture is in the model's own units), written before the objects and
  buttons (the game looks an image up when it reads a field that names it); the object's `ButtonImage` and
  `SelectPortrait` and the `ButtonImage` of the map's build buttons of it name them. Done again, the blocks are
  replaced. Defaults: yaw 30, pitch 25, zoom 1, Water. The clients have no button for it yet.
  `GET /map/cameos` lists the map's ModelCameo images, `GET /map/cameos/<image>` draws one as the game does
  (`end_model::CameoRenderer`, from the open game's files) and answers its size, `model_pixels` (how many pixels show a
  model; 0: nothing could be drawn), `models`, `warnings` and `png_base64` (the picture), so an agent sees a picture
  before it plays. `end-editor-cli <zh> --base <base> --render-cameo <ini> <image> <out.png>` does the same from a file.
  The editor reads `ModelCameo` blocks with `cameos/model_cameo_reader.h`, the fields, defaults and limits of the game's
  `GameClient/ModelCameoCollection.cpp`.
  `map.ini.set\t<text>` (06/12/2026) replaces the whole map.ini with the text (line breaks written `\n`; `""` leaves
  no objects), one undo step: what an agent that has a map.ini of its own (the tech shipyard's,
  `scripts/qa/maps/shipyard/map.ini`) sends instead of opening the map again with the file beside it. The objects are
  worked out again at once, so `map.place` of an object defined there works in the next command. Note: `map.ini: N
  lines, M objects`. The clients have no button for it yet.
- **The store**: `objects` gets `layer` ("" the game's, `copy`, `override`, `map`), `display_text`
  and the edited fields (`command_set`, `build_cost`, `build_time`, `scale`, `tint_r/g/b`,
  `max_health`, `armor`, the weapons `weapon_primary/secondary/tertiary` with `damage_*`, and what the map
  changes: `map_changed`, `changed_slots`): with a map open its rows are the objects on that map, a copy is a row of
  its own; the game's rows come back when the map closes or an object is reverted. `layer` (one row:
  counts, edited, map.ini and map.str text, the last message), `layer_weapons`, `layer_notes`,
  `command_sets` (every set's filled slots), `command_buttons`, `armors`, and `map_objects.scale` /
  `tint_r/g/b`. `status.objects_revision` grows when they change, so a client re-reads only those.
- **Drawing**: the map view draws a placed object's model scaled by its template's Scale about its
  origin and multiplies its lit color by the tint (both clients' model shaders); picking and the
  selection box use the scaled bounds. An object whose Draw modules carry END's `Offset = X: Y: Z:`
  (`W3DModelDraw`, END-SHIPYARD-DESIGN.md 10) is drawn as one model made of all of them, each moved by its
  offset (`ObjectInfo::pieces`; later Draw modules without an offset, such as tread or upgrade draws, are
  not read); the Objects mode's single-object preview still shows the first model only. The preview does the same, over a 10-unit ground grid when the
  scale is not 1. A map object is placed like any other (it is in the picker and the table).
- **The game**: `-testMapObject <template>` (with `-headless -testMap`) prints what the game made of
  one template: `TEST_MAP object <name> template=yes cost=… scale=… tint=… placed=… built_by=<object>:<slot>,…`.
  `-testMapListObjects <template;...>` prints every object of those templates after the last frame (`TEST_MAP
  list_object`: owner, position, over water, disabled, underpowered) and its build buttons (`TEST_MAP list_button`: the
  owner's prerequisites and `BuildAssistant::canMakeUnit`).

Windows client: the Objects mode shows the open map's own objects with a Layer column ("Map copy",
"Map edit", "Map"), a "Name in game" and a Cost column, and a sidebar entry "This map: <map> (n)". The
detail pane's "This map" section has Copy to This Map… (a name prompt) and Edit for This Map for game
objects; a map object gets its name in game, scale, color tint (R/G/B sliders 0–2 with fields and a
swatch), build cost, build time, health, armor, each weapon's damage, the 2×7 command grid of slots 1–14
(slots 15–18 listed when filled), and Delete from Map or Revert to Game. Each slot has a menu: Ability
from Another Object… (an object, then one of its buttons), Build Unit…, Move Left/Right, Empty Slot. The
object's notes are listed under it, and a "map.ini" expander shows the file as it will be written. The
preview and the map view draw objects with their template's Scale and ColorTint (D3D11: tint in the
model pixel shaders, scale in the instance transform).

Checked (28–29.11.2026):
- Core: `ctest` — 76 test cases, 2418 assertions on macOS (MSVC x64 in the Windows 11 ARM64 VM: 76,
  2419): the lossless INI text and map.str, the whole scenario through the C ABI on made-up game data
  (copy, fields, damage, ability, build button, the map.ini text and its block order, placing the copy,
  save, open again, another map), delete/revert/refusals, the notes of a broken map.ini.
- Real game data: `--roundtrip-map-ini` 93 of 93 files byte for byte; the scenario sent to
  `end-editor-cli --serve` with curl on Tournament Desert (which has a map.ini of its own, kept), saved,
  then the game built from this branch: `run.sh -headless -testMap <saved map> -testMapObject
  AmericaInfantryColonelBurtonRed` → `TEST_MAP object AmericaInfantryColonelBurtonRed template=yes
  cost=3000 scale=2.000 tint=1.000,0.300,0.300 placed=1 built_by=AmericaBarracks:5`, `color_tint …
  R=1.000 G=0.300 B=0.300`, `TEST_MAP ok frames=300 mode=skirmish`. The map saved by the UI check in
  the VM gives the same lines.
- macOS UI: `END Editor --ui-check-mapobjects <zh> <base> "Tournament Desert" <save name> <game app>
  <out.txt>` (`macos/MapObjectsCheck.swift`) in the gui-sandbox VM: the owner's scenario above with
  real input — rows clicked, fields typed, the slot buttons and sheets clicked, a right click on the map
  places the copy (drawn at scale 2, tinted), Save Map As, the map.ini/map.str text checked, Play with
  the game built from this branch: 70 ok, 0 FAIL. It writes `SHOT <name>` and waits at the points worth
  a screenshot. The main `--ui-check` in the same VM: 195 ok and the same two failures as master's app
  there (the wheel and ⌘-swipe zoom checks find no ground under the cursor in this VM's window).
- Windows: `--ui-check` 177 ok, 0 FAIL (with copying a template, typing its scale, cost and tint,
  checking map.ini and deleting it); the scenario over the agent server in the app.
- Windows, 29.11.2026 (Parallels VM "Windows 11 (2)", ARM64, the x64 app): `END Editor.exe
  --ui-check-mapobjects <zh> <base> <map path> <save name> - <out.txt>` (`UICheck.cs`,
  `MapObjectsScenario`): the owner's scenario with real input (UI Automation on the real controls: the
  table's rows, the name prompt, the fields typed with Enter, a slot's menu, the Ability and Build Unit
  pickers; messages posted to the map view: a right click places the copy, the wheel zooms to it,
  Ctrl+Z / Ctrl+Y), undo and redo through Edit > Undo, This map's Undo / Redo and Ctrl+Z on the map view,
  the map view's pixels with the tint taken away and undone, Save Map As, the map.ini/map.str files read
  back, every step undone past the save and redone; screenshots of the window at each step
  (`shots/*.png` next to the report; the map view's area is its offscreen frame, since the screen
  capture in the VM keeps an old frame of the Direct3D swap chain). It found that the map view did not
  redraw placed objects when only their template changed (a tint or scale after placement): the
  renderer compared the scene with itself, which the model updates in place; fixed in `MapRenderer.Show`.
  With the command set's +, purple and game values (the same day): `--ui-check-mapobjects` 105 ok, 0
  FAIL (ChinaCommandCenter's game values without a map, the barracks read-only, Edit for This Map, + Add
  Button > Build Unit… and > Command Button…, a refused +, purple fields and slots, undo/redo of them);
  the main `--ui-check` 180 ok, 0 FAIL; core tests 78 cases / 2667 assertions (MSVC x64). The process
  tests (`Launch: stopping…`, `Flow: Play again…`) failed twice inside build.ps1 while the Mac host was
  compiling (the VM starved; a fake game did not start within 500 ms) and passed run on their own.
- macOS, 29.11.2026 (gui-sandbox VM): `--ui-check-mapobjects` 86 ok, 0 FAIL (with the undo/redo, purple,
  read-only game values and "+ Add Button" checks; Play skipped). The main `--ui-check` was not run.

**Undo and redo** (one history for the whole map): `map.undo` / `map.redo` (⌘Z / ⇧⌘Z, Ctrl+Z / Ctrl+Y,
Edit > Undo / Redo, the placement bar's buttons, and Undo / Redo under "This map" in the Objects mode,
since a text field just typed in keeps ⌘Z for its own text) go back through placed objects and the map's
objects alike, in the order they were made: a copy, a field, a tint, damage, an ability, a slot, a build
button, Edit for This Map, Delete, Revert. Each `mapobj.*` edit that changes the files is one step (a
field is sent when Return is pressed or it loses the focus, a tint slider when it is let go: one step,
not one per key or pixel); one that changes nothing (a field set to what it is) or is refused makes no
step, and a refused edit leaves the files as they were even when it got halfway. A step keeps the
map.ini and map.str as `LayerFiles` (`core/src/layer_files.h`: the line-for-line `ini::Document` and
`MapStrings`) before and after, in the map document's own history (`MapDocument::recordLayer`), so
undo restores the exact text both files had, the objects are worked out again from it, and the placed
objects of those templates are drawn again (scale, tint). The note says what was undone ("Undone:
AmericaBarracks builds …"). The map counts as edited when the history is away from where it was saved,
and the layer when its files differ from the saved ones: undone back to the save, nothing is unsaved.

Not yet: editing other fields or modules (only those above; the rest stays as written in map.ini); a
copy that is independent of its original in the game (an `Object` block written in full, which needs
the default modules of DefaultThingTemplate removed by hand); editing Prerequisites.

## What works (step 10: the map's scripts, read-only)

The Maps mode has a **Map | Scripts** switch above the map (both clients). **Scripts** shows the open
map's scripts the way WorldBuilder's script dialog does, without changing anything:

- A tree: each player of the SidesList (the neutral one as "(neutral)", like WorldBuilder), its script
  groups, then its scripts outside a group (WorldBuilder's order); a player (or group) with nothing in it
  has no disclosure arrow. A map without any script says so above the tree ("This map has no scripts."
  and what that means in play) and has no search field. Each player row shows its faction, counts and
  its role, and WorldBuilder's marks as tags: S subroutine, D "Deactivate upon success", the
  difficulties when not all three, "Ns" "Evaluate every N seconds"; inactive ones struck through; a
  warning count where a condition or action is shown raw. A search field over names, comments and every
  sentence ("scripts found: N", the tree opened to them, the text marked in the sentences).
- A script's details: name, WorldBuilder's label (`[ns A D] [E N H]name`), comment, its flags, then
  **If**: the OR blocks, each a box of AND-ed conditions; **Then**: the actions; **Else**: the false
  actions (when it has any), with the condition and action comments. Each line is the sentence of its
  template with the parameters put in, exactly as WorldBuilder writes it (`Condition::getUiText`,
  `Parameter::getUiText`: "Team 'teamA' has been destroyed.", "Counter 'kills' IS Greater Than or Equal
  To  5 "), the parameters' values highlighted, and under it the name WorldBuilder lists it under
  (`Data/Scripts/Scripts.ini`'s `UIName` when the game has it, else the code's) and its internal name.
  A group's details list its scripts; a player's its name in the file, display name, faction (side),
  human, counts.
- **Hints** in plain, short words a map maker reads (no engine names or file paths in the text; where the
  engine does it is the hint's `source`, shown as its tooltip), where the original is not obvious, checked
  in its code: what the game runs every frame and
  when Then and Else run (`ScriptEngine::update`, `evaluateConditions`); on a map with two or more start
  positions what a multiplayer or skirmish game does with the players and their scripts
  (`SidesList::prepareForMP_or_Skirmish`: only the players of faction FactionCivilian are kept, with
  their scripts; `Player::initFromDict`: an AI player gets a copy of the scripts of the first player
  whose faction has its side, names qualified with its start position, the first human player a copy
  of the FactionCivilian player's; `Data/Scripts/SkirmishScripts.scb` when no other player has scripts;
  `MultiplayerScripts.scb` added with two or more teams), else that a mission keeps every player's
  scripts; per player its role ("map rules", "AI template" of side X, "not used in MP", the neutral one
  removed in multiplayer); per script what its flags do (inactive, subroutine and `Run subroutine script`,
  Deactivate upon success, Evaluate every N seconds, the difficulties, no conditions = false) and the
  special names it uses (`<This Player>`, `<Local Player>`, `<This Player's Enemy>`, `<This Team>`,
  `<This Object>`, `ThePlayer`).

**How the core reads them** (`core/src/map_scripts.h`): the PlayerScriptsList chunk inside SidesList is
read once, when the map is read, into typed values: a ScriptList per player (an entry is a
`std::variant<Script, ScriptGroup, UnknownScriptChunk>`, in file order), a script's OR clauses of
conditions, its actions and false actions, each a type, the internal name it stores (Condition version
4, ScriptAction version 2 on) and its parameters (`std::variant` of the plain int/real/string and the
COORD3D x, y, z). Like the engine (`Scripts.cpp`), a stored name that is another type's picks that
type's template ("matched by name"), the older forms the engine repairs are repaired the same way
(parameters added with their defaults, e.g. camera moves without ease-in and ease-out; the line's note
says so), and ReadParameter's renames are applied. A chunk the engine does not read, a type without a
template, a parameter type the editor does not know or another number of parameters than the template
are never dropped: the line is shown as what it stores, with a note of what the game does with it
(False, a Null operation). A damaged chunk is a problem of the part it is in; the rest is read. The
file keeps every byte (SidesList is copied as it is).

**The templates as data** (`core/src/script_templates.h`): the core does not link the engine, so the
templates of ScriptEngine::init() (internal name, ui name, parameter types, the sentence's parts) and
the enums of Scripts.h are kept as generated tables, `core/src/script_templates.inc` and
`core/src/script_parameter_types.inc`. `end-editor-cli --script-templates <repository>` writes them
from the engine's source (`core/tools/script_template_source.h`: it reads every `curTemplate->m_... =`
statement of ScriptEngine::init() in order, the way it runs, so a template set twice keeps the last
values), and a core test reads the source again and fails when the tables differ (it is skipped when
the checkout has only Editor/). The END actions appended at the end (`OIL_DERRICK_*`) are in them like
any other. Ported by hand (no test can compare them): the words of `Parameter::getUiText` per parameter
type and the "heal old files" repairs of `Scripts.cpp`.

**The store**: written while the map opens, a step per top-level script or group after the objects
(release build: MD_GLA05, 677 scripts, opens in 0.68-0.82 s with them, 0.67-0.68 s without; the UI does
not wait, the map is shown when it is ready): `map_script_players` (role, hint, counts),
`map_scripts` (groups and scripts: flags, WorldBuilder's label, counts, problems, the lower-case search
text), `map_script_lines` (section if/then/else, OR clause, type, internal and template name, status,
note, the sentence), `map_script_parts` (the sentence's parts: text or a parameter with its type and
what it stores), `map_script_hints` (the map's, a player's or a script's). The clients read the tree when
the map is ready and a script's lines when it is selected.

Checked (29.11.2026):
- Core: `ctest` — 85 test cases, 3530 assertions on macOS (new: the tables against the engine's source,
  made-up script chunks of every kind: OR and AND, version 1 conditions without a name, a type matched by
  its name, an unknown action, a parameter too few, an unknown chunk in a script, a damaged action, a
  group inactive and a subroutine, COORD3D and ANGLE parameters, `<This Team>` and `<This Player>`; a
  PlayerScriptsList that is no chunk; both saved byte for byte; the store's rows, the hints, Scripts.ini's
  names; WorldBuilder's words per parameter type).
- All maps of the game (`end-editor-cli --all-maps`): 150 of 150 open without warnings; 87 have scripts:
  443 players with scripts, 2294 groups, 23906 scripts, 33890 conditions, 81991 actions and 572 false
  actions, every one with its template (0 unknown, 0 with other parameters than their template, 0 scripts
  or groups not read to their end); 977 of them are older forms the game repairs. `--roundtrip-maps`
  150 of 150 byte for byte. Core tests with MSVC x64 in the Windows 11 ARM64 VM: 85 cases, 3531
  assertions (the templates test ran there too, with the engine's two files copied next to Editor/).
- Windows (`--ui-check-scripts` on MD_USA04 and Tournament Desert, Parallels VM): 48 ok, 0 FAIL: the
  player with the most scripts, its group, a script, every sentence against the store, the hints, a
  search ("reinforce": 23 found) and a found script with 20 OR blocks, the multiplayer map's
  FactionCivilian and AI template players, back to the map.
- macOS (`--ui-check-scripts`, gui-sandbox VM): the campaign part passes (38 ok); opening the second
  map from the map list after the search did not load it in the check's last run (3 FAIL: the map list
  click, so its multiplayer hint and players were not reached). The multiplayer part passed in an
  earlier run of the same check on this branch; the step that switches maps is the check's, not the
  Scripts pane's, and is not fixed.

Checked (30.11.2026, the plain-words notes, no arrow without content, a map without scripts): core
`ctest` 86 test cases (3584 assertions on macOS, 3585 with MSVC x64 in the Windows VM); macOS
`--ui-check-scripts` (gui-sandbox VM; MD_USA04, "reinforce", Tournament Desert, Bitter Winter) 63 ok,
0 FAIL; Windows (Parallels VM) 65 ok, 0 FAIL.

## What works (step 11: END triggers, design phase 3)

The Maps mode switch is **Map | Triggers | Legacy scripts** (both clients); Legacy scripts is step 10's
read-only view of EA's scripts. **Triggers** edits the map's END triggers
(`docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md`, 12), Warcraft III style:

- On the left the tree: categories (folders) and their triggers, a trigger without a category at the
  top; "triggers: N, variables: N, errors: N"; New Category…, New Trigger…, Variables…. Purple: what
  differs from the game's original or default (12.1); the game has no END triggers, so triggers,
  categories and the map's variables are drawn plain (never purple). A trigger with checker errors says "errors: N"; a disabled one is struck through.
- On the right the trigger: its name (Return renames it, and the `trigger("...")` arguments that name
  it), its category (moves it), Delete, Enabled, Initially on, its comment, then **Lines | Text**.
- **Lines**: Events, Conditions, Actions with a + each (and Then / Else under an if); each line is
  its function's phrase with the arguments as links ("Set **Tension** to **Min(0, 1000)**"), a
  nested call's arguments links of their own. A click on one opens the argument dialog: Preset
  (constants of its type: the map's areas, the object types with an oil income, players, string labels,
  triggers, true and false), Variable (of its type, the predefined ones too), Function (calls that
  return the type, with their default arguments, changed afterwards by clicking them), Value, for
  integers Arithmetic, or the expression as Text. A line is dragged by its handle (≡) onto another row
  (it goes after that row; onto a header to the start of its list; only into a section of its kind,
  never into itself), and its context menu has Edit Line…, Turn Off / Turn On (a line turned off is a
  `//` comment, shown grey) and Delete. A line with a checker error is red with the message under it.
- **Text**: the trigger's canonical text, editable; Apply sends it (`triggers.set_text`): a text that
  does not parse is refused and the error is listed at its line and column with the line and a caret
  under the column; the checker's errors of the applied trigger are listed the same way. (macOS: a plain
  NSTextView, because SwiftUI's TextEditor turns `"` into curly quotes.)
- **Variables…**: the map's variables (name, type, initial value; Add, Delete), then the predefined
  variables: `DepositAmount` of every object type with an oil income (an `AutoDepositUpdate` module),
  its value in the game's INI (the map's map.ini over it), and this map's start value. A start value
  other than the game's is purple; typing the game's value back (or clearing it) stores nothing.

**The core** (`core/src/triggers/`, `core/src/editor_core_triggers.cpp`): the set is `MapTriggers`, its
tree and canonical text (the EndTriggers library's `Parser`, `Printer`, `Checker`). Every command
(`triggers.*`, `include/end_editor/editor_core_c.h`) is read once at the C ABI (`TriggerCommandParser`:
paths like `actions/2/then/0` and `actions/1/value/left`, lines, expressions and trigger texts into the
model; malformed is refused before anything runs, a text that does not parse with where it is), runs on
a fresh tree read from the text (`TriggerEditor`), and the result is printed and read back, so a refused
edit changes nothing and the tree has the canonical text's positions. The text is part of `LayerFiles`
(`layer_files.h`): every trigger edit is one step of the map's one undo history, next to the object edits
and map.ini, and undo restores the exact text. After every change the checker runs with the map's names
(its polygon triggers, the game's and the map's object types, the map's and the game's string labels) and
the store gets `map_trigger_categories`, `map_triggers` (with its canonical text), `map_trigger_lines`
(section headers, lines, Then/Else rows with their paths, where a dropped line goes, the first error),
`map_trigger_parts` (each piece of a phrase with the argument path, the type it must be, its text form,
and the "?" `help` of that type when it is an engine term), the lines' `help` (the engine terms they use),
`map_trigger_errors` (with line and column in the trigger's text), `map_trigger_variables`,
`map_predefined_variables` (purple computed here), `map_trigger_presets`, `map_trigger_apply` (the
last Apply's answer) and `trigger_functions` (the function table, for the pickers, with each engine
term's `help`); the map row's
`trigger_revision` and `trigger_errors`. The `.endmap`'s trigger tables are written on save and read on
open (a row that does not read back refuses the map); Save writes only END maps (02/12/2026), so there
is no EA `.map` save to refuse; Play refuses while the checker has errors. The INI reader now reads
an `AutoDepositUpdate`'s `DepositAmount` (`ObjectInfo::depositAmount`).

Checked (01/12/2026):
- Core: `ctest`: 131 test cases, 8569 assertions on macOS (new `editor_triggers_tests.cpp`: every command
  through the C ABI and read back from the store, the refusals at the boundary and when they run, one
  undo step per edit and undo/redo of the whole set, saved → edited → undone → saved byte for byte and
  opened again byte for byte, the `.endmap` trigger rows, purple of a predefined start value on and off,
  checker errors with their line in the trigger's text, Play refused, the agent requests). Each test
  makes its files in a folder of its own (`tests/temporary_folder.h`: `end-editor-tests-<name>-<random>`
  in the temp folder, removed when the test ends) and the `END_EDITOR_AGENT` test takes the first free
  port it can get, so two runs at the same time (two checkouts) do not meet: run twice at once, both
  passed (131 cases each).
- macOS (`--ui-check-triggers`, gui-sandbox VM, Tournament Desert): 62 ok, 0 FAIL.
- Windows (`--ui-check-triggers`, Parallels VM): 64 ok, 0 FAIL (the drag with the real mouse); core tests with MSVC x64 there: 131 cases, 130 passed, 1 skipped (the templates test without the engine source), 7863 assertions. The WPF core needs `/bigobj` now (the store has many sqlite_orm types). The Windows screenshots of that run showed an empty "New trigger" dialog over the pane from step 2: the check posted Enter to the main window while the dialog's name field had the focus; the field took it (Add), and so did the main window's New Trigger… button, which held that window's keyboard focus after the check's UI Automation Invoke, and its Enter opened a second dialog (a stack trace of the second `NameDialog` showed `ButtonBase.OnKeyDown`). A user's key goes to the active window, the dialog, so a user did not see it. Fixed (01/12/2026): the check sends Enter to the window the field is in and checks that the dialog is gone afterwards ("the name dialog is closed…", which fails on the old code); the name dialog has Add as its default button and Cancel as its cancel button (Enter and Esc wherever its focus is) instead of its own Enter handler. Then: `--ui-check-triggers` 66 ok, 0 FAIL, no dialog left in the screenshots; `--ui-check-scripts` 66 ok, 0 FAIL (the segment "Legacy scripts"); `--ui-check` 181 ok, 0 FAIL, Play gave the stand-in game `-testMap …\Maps\__EditorTest\__EditorTest.endmap`; core tests with MSVC x64 131 cases (130 passed, 1 skipped), 7921 assertions.
- Not done yet: copy and paste of lines; the GUI's category filter and search in the function list
  (macOS has the search). (Failed lines from the last test play: "Test play errors" below.)
- The macOS window when the app is started with arguments (01/12/2026): AppKit takes every command line
  argument that names an existing file or folder as a document to open, so a launch with a check's
  arguments (the game folders) got an open-documents event instead of open-application, and SwiftUI's
  WindowGroup opened no window (the VM's run scripts had opened one with File > New END Editor Window).
  The app registers `NSTreatUnknownArgumentsAsOpen = NO` before it starts, so its arguments are never
  documents: in the gui-sandbox VM `open -n "END Editor.app" --args /tmp` had no window before and one
  after; `--ui-check-triggers` 62 ok, 0 FAIL and `--ui-check-scripts` (MD_USA04, "reinforce", Tournament
  Desert, Bitter Winter; the segment now "Legacy scripts") 63 ok, 0 FAIL, launched plainly (one earlier run
  of it had 1 FAIL, a click on the PlyrCivilian row that missed; the rerun passed).
- Play writes `__EditorTest.endmap` (01/12/2026, gui-sandbox VM, the game built from master): `--ui-check`
  194 ok and the two wheel and ⌘-swipe zoom failures this VM always has; its Play part passes (the game
  prints `TEST_MAP start map='…/__editortest/__editortest.endmap' mode=skirmish … faction=FactionChina`).
  Two things were wrong on the way: the game stopped at start with "FATAL: Unknown exception" because the
  VM's user Maps folder had the 9-byte "not a map" files of this check's Replace step (fixed in the
  engine's map cache), and the check looked for `__editortest.map` in the game's start line (now the test
  copy's own file name). `--ui-check-mapobjects` 91 ok, 0 FAIL with Play: its "the test copy is an END map
  file with the map.ini" looked for the map.ini's bytes in the file in one piece, but a map.ini larger than
  a page (Tournament Desert's own plus the copy's blocks, 4.4 KB) is split over SQLite overflow pages; it
  reads the test copy's `map_ini` row now.

### Test play errors (02/12/2026, design 10.4)

The game writes one `TRIGGER_ERROR frame=… trigger="…" path=… line=… column=… length=… kind=… message="…"`
line per failed trigger and kind of error to its output (design 9.9; the format is unchanged). Play's
`play.log` is followed by the core while the game runs (`core/src/play/`: `PlayLogReader`, a whole line at
a time; `TriggerErrorLineParser`, a line into a typed `PlayTriggerError` or a refusal: a cut or malformed
line is skipped whole) and once more when it ended; `play.read_log\t<path>` reads any game output file the
same way (a game started by hand, the UI checks). A new Play, `play.read_log` or another map starts again
without the errors before. The errors are kept for the open map and written with the triggers:
`map_trigger_run_errors` (in the log's order, with the trigger and line rows they name; 0 when the map
has no trigger of that name or no line at that path, e.g. edited away), `map_triggers.failed`,
`map_trigger_lines.run_error`; an edit after the play keeps them. Both clients: the failed trigger is
marked "failed in test play" in the tree (macOS: a ⚠ on its category too, which may be closed), the
failing line is red with "Test play: <message>" under it, the text view lists it at its line and column,
and "Last test play: N runtime errors" above the tree lists them; a click on one selects its trigger and
line (marked and scrolled to; macOS opens its category; a start value's error opens Variables…). The
agent server has them in `/map/triggers` and `/map/triggers/<name>`.

Checked (02/12/2026):
- Core: `ctest` 162 test cases, 9740 assertions on macOS (new `play_trigger_errors_tests.cpp`: the
  design's line, every kind, a start value, UTF-8 names with escapes, fields in another order and
  unknown ones, every cut of a line and the malformed ones refused with their reason, `PlayLogReader`
  on a growing log (partial lines, `\r\n`, a too long line, a log written again, 2.6 MB in parts);
  `editor_triggers_tests.cpp`: a play.log read into the store, the trigger, line and line row of each
  error, a start value's variable, a trigger the map does not have, the agent reader's answer, the marks
  kept by an edit, cleared by a log without errors, by Play (a stand-in game that writes one line, on
  macOS and Linux) and by opening the map; `end_triggers_machine_tests.cpp`: the VM's own
  `RuntimeErrorPrinter::logLine` read back field by field).
- End to end (macOS, the game built from this branch): `run-end-trigger-tests-macos.sh` 31 of 31; its
  `EndTriggerTest.endmap` opened in `end-editor-cli --serve`, `play.read_log` of the headless game's log:
  `/map/triggers` has one run error, `Overflows` failed; its line 7, column 15, length 10 in the
  trigger's text is `Big + 1000` of `set Big = Big + 1000`, the line `actions/0` has the error.
- macOS (`--ui-check-triggers`, gui-sandbox VM, Tournament Desert): 74 ok, 0 FAIL (step 10: a play.log
  with two errors, a cut line and other output; the marks, the red line, the click, the text view, then
  a log without errors).
- Windows (`--ui-check-triggers`, Parallels VM): 77 ok, 0 FAIL; core tests with MSVC x64 there 162 cases (161 passed, 1 skipped), 9017 assertions. Found on the way: the text view kept the last map's draft and Apply answer when a map was opened again (the check's step 9 left a broken text there); it starts from the trigger's text on another map now.

### Object events and the "?" help (02/12/2026, design 9.10, 12.6)

The trigger language's death events follow the engine: `object.did_die()` (was `unit.dies()`,
`Object::onDie`: the object is already dead and the kill counted, but still on the map),
`object.will_destroy()` and `object.did_destroy()` (`GameLogic::destroyObject`, before anything and at
its end, when the object is DESTROYED); no `will_die`. Conditions in the engine's terms:
`object.is_kind_of(event.object(), kind_of("STRUCTURE"))`, `object.test_status(event.object(), object_status("SOLD"))`,
`event.death_type() == death_type("CRUSHED")` and `event.kill_scored()`; `kind_of`, `object_status` and
`death_type` are typed values with the engine's own names (the checker refuses any other), and the argument
dialog offers all of them as presets (since 03/12/2026 also `radar_event_type`, the engine's `RadarEventType` of
the action `radar.create_event(object, type)`, END-TRIGGERS-DESIGN.md 13.2). The owner of an object is the engine's
too: `object.controlling_player(object)` (`Object::getControllingPlayer`) and `player.is_playable_side(player)`
(`Player::isPlayableSide`: not the civilians, the neutral player or an observer), END-TRIGGERS-DESIGN.md 13.3. The language uses the engine's word for what dies, an `Object`: the
value type `object`, `event.object()`, `object_type("X")` (a ThingTemplate), `object.is_structure`;
never "unit" (the engine has no Unit class). Every engine term in the Triggers tab has a small "?": the lines that
use one (`trigger.help.<path>`), the function lists (`newLine.help.<id>`, `argument.functionHelp.<id>`) and
the argument dialog of a KindOf, ObjectStatus or DeathType (`argument.help`); hover shows the text as a
tooltip, a click opens it (macOS a popover, Windows a pop-up; `<id>.text` is the shown text). The text is
the core's, one source for both clients (the EndTriggers library: `FunctionEntry::help`,
`valueTypeHelp`); the clients only draw it.

Checked (02/12/2026):
- Core: `ctest` 166 test cases, 10054 assertions on macOS (the object events and the engine's enumerations
  in the checker and the VM with a mocked engine, the engine name lists, the help of every engine term, the
  help in the store: a line's terms once each, a KindOf argument's part, a line turned off, the presets);
  MSVC x64 in the Parallels VM 166 cases (165 passed, 1 skipped), 9331 assertions.
- The game (macOS, this branch): `run-end-trigger-tests-macos.sh` 52 of 52 (21 new: the barracks did die
  once, its 12 debris objects too, will/did destroy in that order, a KindOf condition leaving only the
  building, DESTROYED only at did_destroy, no kill scored without a killer, the same object events after a
  save and load).
- macOS (`--ui-check-triggers`, gui-sandbox VM): 105 ok, 0 FAIL (step 11: the "?" in the function list,
  on the line and in the KindOf argument dialog, its text the store's, the KindOf presets). Found on the way:
  a "?" inside a list row's button is neither clickable nor in the accessibility tree; it sits beside it.
- Windows (`--ui-check-triggers`, Parallels VM): 110 ok, 0 FAIL (the same step with the pop-up).

## What works (step 12: polygon triggers, the areas of triggers)

The map's named areas for scripts and triggers (`area("Strait")`, END-TRIGGERS-DESIGN.md 13) are the
engine's **polygon triggers**, and the editor calls them that (the "?" of the term says that scripts call
one a trigger area and END triggers `area("Name")`).

**What a polygon trigger is in the engine** (`Core/GameEngine/Include/GameLogic/PolygonTrigger.h`,
`Core/GameEngine/Source/GameLogic/Map/PolygonTrigger.cpp`):
- Saved in the map's `PolygonTriggers` chunk (`ParsePolygonTriggersDataChunk` / `WritePolygonTriggersDataChunk`,
  `K_TRIGGERS_VERSION_1..4` in `MapReaderWriterInfo.h`): a count, then per trigger its name (`m_triggerName`), from
  version 4 (Zero Hour) its layer name (`m_layerName`, WorldBuilder's layers only), its id (`m_triggerID`), from
  version 2 the water flag (`m_isWaterArea`), from version 3 the river flag (`m_isRiver`) and the river start
  (`m_riverStart`), then its points (`ICoord3D`: whole x, y, z). A trigger of fewer than 2 points is dropped while
  reading; a version 1 chunk gets a default water area. `s_currentID` is one past the largest id read.
  `m_exportWithScripts`, `m_shouldRender` and `m_selected` are not saved (WorldBuilder's).
- Uses: scripts find one by its name and take the first of that name (`TerrainLogic::getTriggerAreaByName`;
  "enters/exits/inside area" conditions, guard and attack areas, `Object` tracks the areas it is in); END triggers
  link `area("Name")` to the first one of that name (`EndTriggerFunctions::linkArea`) and test `area.contains` with
  `pointInTrigger` (a ray to +x crosses the outline an odd number of times: no inside with fewer than 3 points).
  With the water flag it is a water area: drawn flat at its first point's height (`W3DWater::renderWater`, needs 3
  points), what is below it there is under water (`TerrainLogic::getWaterHandle`, `getWaterHandleByName`); with the
  river flag too a river (`drawRiverWater`, its points the two banks counted from the river start). A saved game
  refers to them by id (`GameLogic::xfer`).
- WorldBuilder (`PolygonTool.cpp`, `WaypointOptions.cpp`, `WaterOptions.cpp`): a new one is named "Area <id>";
  points are whole units, an area's point gets the ground's height, a water polygon keeps its height; moving the
  whole polygon keeps the heights (`MovePolygonUndoable`); a name used by another polygon trigger or a waypoint is
  refused ("Name already in use").

**The editor** (both clients):
- **The layer**: the "Polygon triggers" checkbox under the map (`polygon.show`, kept by the core): every polygon
  trigger outlined with its name; an area (no water flag) filled see-through; water areas and rivers keep their water
  and get a blue outline and "(water)" / "(river)" after the name. Purple: added or changed since the map was opened.
  The selected one is drawn brighter with handles on its points, also with the layer off. While the Polygon
  Trigger tool is the current tool they are all drawn (and listed) as with the layer on, but the checkbox stays as
  the user left it; another tool draws them only with the layer on (WorldBuilder: `m_showPolygonTriggers ||
  PolygonTool::isActive()`). The core says which in `map_editor.polygons_visible`; the clients draw what it says.
- **The list** (the inspector column while no object is selected): name, kind, point count, purple; a search field;
  a row selects it on the map (`polygon.select`), Frame or a double click moves the camera to it. The selected one:
  its name (Return renames it, `polygon.rename`), kind, the water and river flags, the river start, the layer and
  the id, each with its "?", and its points; Delete.
- **Editing on the map**: the placement bar's **Polygon Trigger** tool (`placement.polygon`): right clicks add
  points (drawn joined), a right click on the first one (or Return, or Close) makes it ("Area <id>", selected), Esc
  drops it, Delete takes back the last point. With one selected (any tool): a press on one of its points drags the
  point, on an edge inserts a point there and drags it, inside it moves the whole polygon; one undo step at the
  release. A click on the ground while they are drawn (the layer or the tool) selects the (smallest) polygon trigger
  there. Leaving the tool with the layer off drops the drawing and the selected one (`PolygonTool::deactivate`). Delete removes
  the point clicked last, else the polygon trigger. Selecting objects and a polygon trigger exclude each other.
- **Water and river flags are shown, not edited**: what they do is clear in the engine (above), but a water area
  also needs its water height (its first point's z), and a river WorldBuilder's bank layout and river start; that
  belongs with a water tool the editor does not have yet. New polygon triggers are areas (no flags, no layer). A water
  area's points can be moved; they keep its height, and its water follows (`map_water` is written again).
- Undo and redo go through the map's one history (`MapDocument`), with the objects, the map's own objects and the
  triggers. Saved into the `.map` (and the `.endmap`, which holds the same chunks): the `PolygonTriggers` chunk is
  written in the layout of its version only when the polygon triggers differ from the map's as read, so an untouched
  map stays byte for byte; a map without the chunk gets one (version 4) at the end.

**Commands** (`core/src/polygons/commands/`, one type per header, read by `PolygonTriggerCommandParser`, run by
`PolygonTriggerEditor`; ids are the map's `m_triggerID`; points are `x,y` pairs separated by `;`, world units):
`polygon.create\t<name>\t<points>` ("" names it "Area <id>"; three points or more), `polygon.points\t<id>\t<points>`
(all of them), `polygon.move_point\t<id>\t<index>\t<x>\t<y>`, `polygon.insert_point\t<id>\t<index>\t<x>\t<y>`
(0 .. the count), `polygon.delete_point\t<id>\t<index>` (refused below three points), `polygon.move\t<id>\t<dx>\t<dy>`,
`polygon.rename\t<id>\t<name>` (refused when another polygon trigger or a waypoint has it, or it is empty),
`polygon.delete\t<id>`, `polygon.select[\t<id>[\t<point>]]` (none without an id), `polygon.show\t<1|0>`,
`polygon.close`, `placement.polygon`. `map.press` and `map.click_right` take an optional last argument, the pick
radius (the client's 8 view points at the cursor in world units; 10 when not given). Each edit is one undo step; a
refused one makes none and leaves an error note (the agent server's 409).

**Store**: `map_polygons` (trigger id, position, name, layer, kind, flags, river start, point count, added, changed,
bounds, the triangles that fill it), `map_polygon_points`, `map_polygon_draft` (the points being drawn), the map row's
`polygon_revision`, `polygon_count`, `last_polygon`, `map_editor`'s `polygons_shown` (the layer), `polygons_visible`
(drawn: the layer or the polygon tool), `polygon_selected`, `polygon`,
`polygon_point`, `polygon_press_x/y`, `draft_count`, and `polygon_trigger_terms` (the "?" help).

**An agent** (above, "Agent server"): `GET /map/polygons`, `GET /map/polygons/<id>` and the commands; e.g. "Strait"
and "Kharg" from coordinates in `scripts/qa/maps/run-editor-area-test-macos.sh`.

**In the game**: `scripts/qa/maps/run-editor-area-test-macos.sh [GeneralsXZH.app] [end-editor-cli]` drives
`end-editor-cli --serve` with curl: Tournament Desert with a ranger an EA script kills at Player_1_Start at 20 s;
"Strait" around Player_1_Start and "Kharg" far from it made with `polygon.create`; triggers counting the deaths in
`area("Strait")` and `area("Kharg")` (the checker has no error; a control trigger with `area("Nowhere")` is its
error); saved as an END map; the game `-headless -testMap` 900 frames: DeathsInStrait = 1, DeathsInKharg = 0, so
the editor's area is the one the game linked.

**UI checks**: `END Editor --ui-check-polygons <zh> <base> <map path> <out.txt>` (macOS,
`macos/PolygonTriggersCheck.swift`) and `END Editor.exe --ui-check-polygons <zh> <base> <map path> <out.txt>`
(Windows, `UICheck.cs` `PolygonsScenario`) walk it with real input: the checkbox (the list and a name label for
each one in view), the "?" (the core's help), the list's search and a row (selected in the store), Frame (the camera
on it), the Polygon Trigger tool's four right clicks and the first point again ("Area <id>", purple, selected, its
points on the ground), the name field (renamed, one undo step), a point dragged on the map (where the mouse let go,
one step), ⌘Z / Ctrl+Z and Edit > Redo, Delete and its undo, the checkbox off; then the Polygon Trigger tool with the
layer off (all drawn, the checkbox stays off), the Object tool (none drawn, none selected), the checkbox on and the
Waypoint tool (drawn); screenshots at each step.

Checked (02/12/2026):
- Core: `ctest` 172 test cases on macOS (4 of polygon triggers: the store and help, every command with its
  refusals and one undo step each, saved into the `.map` and the `.endmap` and opened again, undone back to the
  untouched bytes, drawn / picked / dragged / deleted with the mouse commands; the commands' parsing; the agent
  requests, router and JSON shapes).
- All 150 maps of the archives: `--roundtrip-maps` 150 of 150 byte for byte; `--edit-maps` 150 of 150 (with a
  polygon trigger drawn, a point moved and renamed on each).
- The game (built from this branch): `run-editor-area-test-macos.sh` 17 of 17 (DeathsInStrait = 1, links=2).
- macOS `--ui-check-polygons` in the gui-sandbox VM (Tournament Desert, 7 polygon triggers: 5 areas, 2 water
  areas): 36 ok, 0 FAIL. It found three bugs on the VM's 1024x768 screen, fixed: an edit's prune of the objects'
  selection dropped the selected polygon trigger; the panel asked for more height than the window had (the
  window's layout was pushed and the Metal view covered the bars); the placement bar's one row was wider than the
  screen next to the inspector (the tool picker has a row of its own now). The check hides the map list (as a user
  on a small screen does); where the VM's sidebar was not clickable it opens the map through the model (logged).
- Windows (Parallels VM "Windows 11 (2)", the x64 app, MSVC): the app and the core DLL build; `--ui-check-polygons`
  on Tournament Desert: 42 ok, 0 FAIL (the map opened from the list, the checkbox, the "?" pop-up, search and
  select, Frame, four right clicks and the first point, rename, a point dragged with posted mouse messages, Ctrl+Z
  and Edit > Redo, Delete and undo, the checkbox off; screenshots). The core's MSVC tests: in CI (Unit Tests).
- 04/12/2026 (the Polygon Trigger tool no longer turns the layer on; step 10 of the check): macOS
  `--ui-check-polygons` in the gui-sandbox VM 48 ok, 0 FAIL. Windows (Parallels VM "Windows 11 (2)", the x64 app,
  MSVC x64): `--ui-check-polygons` 52 ok, 0 FAIL (the tool with the layer off: all 7 drawn, the checkbox stays off;
  the Object tool: none drawn, none selected; the layer on: drawn with the Waypoint tool; screenshots); the main
  `--ui-check` 181 ok, 0 FAIL; core tests 189 cases (188 passed, 1 skipped), 16575 assertions.

Not yet: editing the water and river flags, a water area's height and a river's banks (a water tool); the
layer's name labels for very small polygon triggers overlap. (A whole trigger text is one command since
02/12/2026: its line breaks are written `\n`, "Command format" above.)

## What works (step 13: the map's name and strings, the triggers' run order, ⌘S; 03/12/2026)

What an agent building the "Hormuz Playtest" map through the editor had to do by hand (Python on the file):
the map's name, its map.str, and the order of its triggers.

**The map's name** (WorldInfo's `mapName`). In the engine the map list (`MapCache::addMap`) takes WorldInfo's
`mapName`, the label of a string, and shows that string (`GameTextManager::fetch`: the game's string table
first, then the map's map.str; `MISSING: '<label>'` when nobody has it), the file name when there is no mapName,
and ` (n)` after it on a map of n start positions. WorldBuilder's Map Settings edits it.
`map.world_info.set\t<key>\t<bool|int|real|string|unicode>\t<value>` and `map.world_info.unset\t<key>` (one undo
step each; `MapDocument` writes the WorldInfo chunk again only when it differs from the map as read; mapName is
a string of plain ASCII on one line; a map without a WorldInfo chunk is refused, the chunk must come before
SidesList). Store: `map_world_info`, `map_properties` (mapName, the list's name worked out like the map cache,
where it came from: `map.str`, `game`, `missing` or `file`), the map row's `properties_revision`.

**The map's strings** (map.str, inside an END map). `map.str.set\t<label>\t<text>` adds an entry or changes its
text (labels compared without case; the text is the rest of the line, a line break written `\n`),
`map.str.delete\t<label>`; one undo step each, on the line-for-line `MapStrings`. Refused: an empty label, spaces,
quotes or letters beyond ASCII in it (the game matches labels against the map's byte strings), `END`, the same text
again, a label that is not there. Store: `map_strings` (each entry, `game_label` when the game's own string table
has the label, so the game shows its text instead, `used_by`: the map name, an object's DisplayName, a trigger's
`label()`).

**Slot rules** (26/12/2026). What the skirmish and network lobbies let players choose on the map, slot by slot,
and who decides victory: the END map's `map_slots` and `map_rules` (`Core/Libraries/Source/EndMap`, format version
3), shown in Map Properties' Slots section. `map.slots.add` adds a slot any player may take, `map.slots.delete\t<position>`
removes one (the slots after it move up), `map.slots.set\t<position>\t<column>\t<value>` changes one column
(`controller` human, computer, map or any, `controller_locked`, `factions`, `faction_hidden`, `difficulty`,
`difficulty_locked`, `start_positions`, `teams`, `starting_objects`, `starting_money`: the money the slot's player
starts with, a number from 0, empty the lobby's; flags are 1 or 0), `map.slots.clear` removes
them all, `map.rules.set\tvictory\t<engine|triggers>` sets the map's victory rule (engine removes the row),
`map.rules.set\tgeneral_powers\t<on|off>` whether the players have the general's powers (on removes the row),
`map.rules.set\tradar\t<normal|on>` whether every player has the radar from the start (normal removes the row). One
undo step each. A column's value is checked when the command is read; whether the game can play the rules is
checked after each edit (the END map's `SlotRulesChecker`, then the map's start positions: no more slots that take
a start position than the map has, none past its last), and an edit that leaves them unplayable is kept, because
the next edit may make them right: `map_slot_rules_check.problem` says why, and map.save (and Play) refuse the
map with it. Store: `map_slot_rules`, `map_rules`, `map_slot_rules_check`, with the map's properties. An .endmap
opened keeps its rules through Save.

**Map audio** (29/12/2026). A map carries its own sounds and music (the END map's `map_files`
`audio/sounds/<event>.wav` and `audio/music/<event>.mp3` or `.wav`, format version 6; `end_map::MapAudioFileName`),
and the game plays them as audio events of those names while the map is loaded (`MapAudioEvents`).
`map.audio.add\t<event>\t<sound|music>\t<file path>` reads the file into the open map: a sound is a mono .wav (PCM of
8 or 16 bits or IMA ADPCM), music a .mp3 or .wav, checked as the END map checks it (`end_map::MapAudioFileChecker`);
an event of that name already (in any case, of either kind) is replaced. `map.audio.delete\t<event>` takes one away.
The event name is 1 to 64 letters, digits and `_`. Not undo steps: the files are kept beside the map like its
animation clips, and the map counts as edited until it is saved. An .endmap opened keeps its audio through Save.

**Importing scripts** (06/12/2026). `scripts.import\t<file.scb>[\t<player>]` is WorldBuilder's Script dialog Import
(`ScriptDialog::OnLoad`): a script file (.scb, as WorldBuilder exports one: PlayerScriptsList, ScriptsPlayers,
ObjectsList, PolygonTriggers, ScriptTeams, WaypointsList) added to the open map, one undo step. Each script list of
the file goes to the map's player of the same name (WorldBuilder matches by name too); a file of one list goes to
`<player>` when it is given, and must be given for WorldBuilder's "**SELECTION**" export. As WorldBuilder does, the
file's scripts go in front of the player's own scripts and its groups in front of the player's groups, in file order,
and a team whose name the map has already is skipped; the others are added after the map's teams. Where WorldBuilder
asks or guesses, the import is refused and nothing changes: a list for a player the map lacks (WorldBuilder drops it
with a message), a team whose owner the map lacks (WorldBuilder asks for one), objects, polygon triggers or waypoint
links exported with the scripts (not supported yet; empty chunks are fine). The chunks and keys keep their bytes; only
the name ids move to the map's table of contents (`ScriptChunkTranslator`: each chunk header, a Condition's and a
ScriptAction's name key; team keys), names the map lacks are added to it on save. `MapDocument` keeps the SidesList
chunk's data as one undoable value (`changeSidesList`, `SidesListSplicer`), writes the chunk again only while it
differs from the map as read, and reads the sides, teams and scripts from it after each change, so `GET
/map/scripts`, the store's script rows and `GET /map/players` (new teams are owners `map.place` takes) follow. Note:
`Imported N scripts and M script groups for K players, T teams (S teams skipped: the map has them already)`. What
uses it: the computer players' ship teams of `scripts/qa/maps/shipyard/ai_additions.py` (a skirmish side's group
"[END additions] ...", `SkirmishScriptAdditions.h`). The clients have no button for it yet.

**Both clients**: Map > Map Properties…: the map name field (purple when set; Set, Remove), the name the map list
will show and where it comes from (red with "Add <label> to the map's strings…" when the label has no string),
the WorldInfo values, the map.str entries (a click on one fills the fields; Add / Change, Delete). Every term has
its "?" with the core's text (`editor_terms`: WorldInfo, mapName, the list's name, map.str).

**The run order of the triggers** (END-TRIGGERS-DESIGN.md 9.11). In the game it is one list for the whole map,
the order of the map file's trigger rows; categories are folders of the editor, the compiler and the VM never read
them. Within an event the triggers that listen run in that order, each one's conditions and actions before the
next; in a frame the Map initialization triggers first, then the periodic ones due, engine events when they are
raised. Until now the editor kept each category's triggers together (`triggers.add` put a new one after its
category's last one), so the written order "Calm" before "Oil price" could not be made. Now: a new trigger runs last
(added one by one, they run in the order they were added); `triggers.run_order\t<name>\t<position>` (0 first)
moves one past triggers of other categories, its category unchanged; `triggers.move` (the tree, a category change)
puts it among its category's triggers, so the order changes too; `triggers.set_all_text\t<etg text>` replaces the
whole set from what `GET /map/triggers.etg` gives, in its written order (refused: a text that does not parse, comments
outside the triggers, a name twice, a category the text does not list). Both clients: each trigger's number in the
tree, "Run order: n of m", Earlier / Later and the "?" in its detail; `/map/triggers` has `run_order`.

**macOS ⌘S**: File > Save Map writes over the `.endmap` the map was opened from or saved as; an opened EA map asks
for a name with the Save Map As sheet (saved as `<name>.endmap`), like Windows' Ctrl+S.

**The playtest map again, through commands only** (03/12/2026): `end-editor-cli --serve` driven with HTTP:
`map.open` TournamentB, `map.world_info.set mapName string MAP:HormuzPlaytest`, three `map.str.set`, two
`polygon.create` (Strait, Kharg, the installed map's points), one `triggers.set_all_text` with the set in its written
order, `map.save` to a scratch `.endmap`. Compared with the installed `Hormuz Playtest.endmap` (a copy of it opened):
the EA map chunks byte for byte the same (WorldInfo with mapName, the two polygon triggers), the same map.str rows,
categories, variables and every trigger's text; the run order differs on purpose (the installed one has "Oil
price" second, the order the old editor could make; the rebuilt one runs it after "Calm", as written).
`GET /map/triggers.etg` gives back the text sent, byte for byte.

**The second playtest map, scripted** (03/12/2026, END-TRIGGERS-DESIGN.md 13.2):
`scripts/qa/maps/hormuz/build_playtest_map.py <end-editor-cli> <zh> <generals> <out.endmap>` starts
`end-editor-cli --serve` and builds "Hormuz Playtest 2" with commands only: `map.open` TournamentB, the map name
(`MAP:HormuzPlaytest2`), the three strings, one `polygon.create` per area of `hormuz/setup.json` (the test map's
areas), `triggers.set_all_text` with `hormuz.etg` (its comments outside the triggers left out) and `map.save`.
Since the third playtest (03/12/2026, END-TRIGGERS-DESIGN.md 13.3) it builds "Hormuz Playtest 3" (`MAP:HormuzPlaytest3`)
and also gives the four TechOilDerricks to the neutral player: `GET /map/objects?template=TechOilDerrick`,
`selection.set` of their ids, `selection.owner team` (the neutral player's team from `GET /map/players`), read back.

Checked (03/12/2026):
- Core: `ctest` 178 test cases, 16920 assertions on macOS (new: `map_properties_tests.cpp`; the run order in
  `editor_triggers_tests.cpp`; the agent requests, router and JSON shapes); MSVC x64 in the Parallels VM "Windows 11
  (2)": 178 cases (177 passed, 1 skipped), 16197 assertions.
- Real game data: `--roundtrip-maps` 150 of 150 byte for byte; `--edit-maps` 150 of 150 (now with a mapName and its
  string set on each and read back).
- The game (`/Applications/END.app`, built from this branch's base; the game code is unchanged):
  `run-end-trigger-tests-macos.sh` 100 of 100.
- The agent server (`end-editor-cli --serve`) with HTTP: every new command and its refusals (409 with the note),
  `/map/properties`, `/map/strings`, `run_order` in `/map/triggers`, a bad query (400), a POST (405); the playtest
  map rebuilt as above.
- macOS (gui-sandbox VM): `--ui-check` 202 ok (with ⌘S; the road Esc and cursor zoom checks fixed the same day),
  `--ui-check-map-properties` 42 ok, `--ui-check-triggers` 140 ok (with the run order), `--ui-check-polygons` 36 ok,
  `--ui-check-mapobjects` 91 ok, 0 FAIL. It found that a trigger given a category went into a closed folder of
  the tree (fixed: the selected trigger's category opens).
- Windows (Parallels "Windows 11 (2)", the WPF app): `--ui-check` 181 ok, `--ui-check-map-properties` 42 ok,
  `--ui-check-triggers` 146 ok, `--ui-check-polygons` 42 ok, `--ui-check-mapobjects` 106 ok, 0 FAIL.

Not yet: the game's strings in the strings list (search over generals.csf) and a label picked from it in the
trigger argument dialog (END-TRIGGERS-DESIGN.md 12.4); editing WorldInfo keys other than mapName in the UI (the
command takes any); a whole-set text view in the clients (`triggers.set_all_text` is the agent's).

## What works (step 14: the terrain model and its writer, terrain phase T0; 03/12/2026)

Phase T0 of `docs/WORKDIR/planning/END-TERRAIN-EDITOR-DESIGN.md`: the terrain is data the core can change and
write, the ground under every later terrain tool. No tools yet; nothing changes for the user's maps.

- **The model** (`core/src/terrain/`, one type per header): `MapTerrain` is HeightMapData and BlendTileData as the
  engine holds them after reading (`WorldHeightMap::ParseHeightMapData` / `ParseBlendTileData`; the comments name
  the engine's members): width, height, border, boundaries, heights; the four per-cell arrays (`tileIndexes`,
  `blendTileIndexes`, `extraBlendTileIndexes`, `cliffInfoIndexes`); `cellCliffState`, the passability bits in the
  engine's rows of (width + 7) / 8 bytes (until now read and thrown away); the texture and edge texture classes,
  blend tiles, cliff infos and their counts. What the engine reads but does not model is kept so an unchanged
  terrain is written back byte for byte: the "legacy" int of a texture class, out-of-range per-cell indices
  (`TerrainIndexRepair`: read as 0 like the engine's "patch bad maps", the file's value kept for the writer), tables
  of 0 records (some shipped maps say `numCliffInfo` 0, Tournament Desert among them), bits past the last cell.
  `MapFile::terrain` replaces the loose fields the reader had.
- **Reading** (`TerrainDecoder`): every version, like the engine: HeightMapData 1 halved, BlendTileData before 7
  gets its bits from the heights (`initCliffFlagsFromHeights`), version 7's short rows ((width + 1) / 8 bytes) are
  copied into the long ones and the last cells of each row, which version 7 has no bits for, come from the heights
  (the engine without `RETAIL_COMPATIBLE_CRC`, which this game is).
- **The rule** (`CliffRule`): `getCliffState` / `setCliffState`, and `setCellCliffFlagFromHeights`: a cell is a
  cliff (impassable) when its corners differ by more than `PATHFIND_CLIFF_SLOPE_LIMIT_F` (9.8 world units: 16
  height steps or more). The game tests the stored bit, not the rule.
- **Writing** (`TerrainEncoder`): HeightMapData version 4 and BlendTileData version 8, field by field as
  WorldBuilder's `WorldHeightMapEdit::saveToFile` writes them.
- **Undo** (`MapDocument::changeTerrain` / `changeTerrainTables`): a terrain change names the rectangle it changes;
  the 32 x 32 blocks it covers are copied into the open step on first touch (`TerrainBlockCopier`), the commit keeps
  those that changed, the tables are copied whole. One undo goes back through object, layer, polygon, WorldInfo and
  terrain edits in order. `save()` writes the terrain chunks again (in versions 4 and 8) only while a step that
  changed the terrain is done; otherwise their bytes as read, as before.
- **Store and agent server**: `map_terrain_data` (the per-cell arrays and the bits as blobs, the versions and
  counts, stored / rule / painted cliff cells), `map_terrain_classes`, `map_terrain_boundaries`, written when a map
  opens (and after an undo or redo of a terrain step); `GET /map/terrain` and `GET /map/terrain/at` (above,
  "Agent server"; `TerrainReader`, `StoreTerrainReader`). There are no terrain commands yet: T0 has no tool, the
  commands come with the tools (T1 `map.new`, T2 the height commands...).

Checked (03/12/2026, this Mac):
- Core: `ctest` 187 test cases, 17105 assertions (new `terrain_tests.cpp`: the test map's chunks encoded to their
  bytes, out-of-range indices and empty tables written back as read, the rule's 15 / 16 step edge, versions 6 and
  7 read like the engine and read back the same when written as 8, terrain undo and redo with save, blocks across
  block edges, the store rows and both reads; the requests, the router against a fake reader).
- Real game data, `--reencode-terrain` over the 150 maps of the archives: every map's HeightMapData is version 4;
  BlendTileData is version 8 in 116 maps, 7 in 31 and 6 in 3 (base game maps and Zero Hour's older ones). The 116
  encode byte for byte; the 34 older ones, written as version 8 and read again, give the same terrain.
  `--roundtrip-maps` 150 of 150 byte for byte, `--edit-maps` 150 of 150.
- The agent server (`end-editor-cli --serve`) on Tournament Desert: `/map/terrain` (270 x 340, border 35, 19 classes,
  45934 impassable cells stored, 2603 by the rule, 43331 painted), `/map/terrain/at` inside, outside (404) and
  with one number (400).
- macOS client build (`Editor/macos/build.sh`). The clients do not read the new tables yet; the WPF client is
  unchanged.

Seams left for the next phases (not decided, not done): the view's terrain chunks are not rebuilt after a terrain
undo (no command can make one yet; T2's dirty chunks); a tool that writes a cell's index must drop its
`TerrainIndexRepair`; whether a height edit recomputes painted bits is the owner's open item 4; a new map's
lighting, water and sides (T1) are open proposals.

## What works (step 15: water, terrain phase T4; 04/12/2026)

Phase T4 of `docs/WORKDIR/planning/END-TERRAIN-EDITOR-DESIGN.md`: the map's water, made with the mouse or by text,
as the engine reads it and WorldBuilder's water tool makes it. Works on any map (no new-map phase needed).

**What water is in the engine.** A water area is a polygon trigger with the water flag (`m_isWaterArea`, step 12) and a
height on its points; the engine uses point 0's z (`TerrainLogic::getWaterHeight`), WorldBuilder gives every point the
same, whole world units. `getWaterHandle` takes the highest water area whose outline holds the point (rounded to whole
units, `pointInTrigger`); the point is under water when the ground there is below it (`isUnderwater`). So the coast
is where the ground rises above the water, not the outline. The pathfinder makes a cell `CELL_WATER` when one of its
corners is under water (`Pathfinder::classifyMapCell`); only a locomotor with WATER surfaces may enter it
(`validLocomotorSurfacesForCellType`).

- **Commands** (`core/src/water/commands/`, read by `WaterCommandParser`, run by `WaterEditor`; one undo step each;
  heights 0..159.375 world units, kept whole like WorldBuilder's):
  `water.area\t<name>\t<height>\t<polygon:x,y;x,y;x,y | rect:x0,y0,x1,y1>` (made, or the outline and height of the
  water area of that name replaced, its id kept; "" names it "Water Area <id>"; the name of an area or a waypoint is
  refused), `water.fill\t<name>\t<x>,<y>\t<height>[\t<spacing>]` (WorldBuilder's fill, below; refused on ground
  above the height or off the map), `water.height\t<name>\t<height>` (every point; a river is refused: its banks have
  heights of their own, rivers come later). The tool: `terrain.tool\twater` (the other terrain tools come with their
  phases), `water.mode\t<area|fill>`, `water.tool_height\t<height>` (WorldBuilder's default 7).
- **The fill** (`WaterTracer`, `WaterTool::fillTheArea` and `adjustSpacing` ported): from the sample under the point it
  goes west to the first sample above the water, then follows the line where the water meets the terrain cell by cell
  (each step looks at a cell's four corners and turns where they are dry), the crossing put between two samples by
  their heights, along the map's edge where the water reaches it; then the points are thinned to about 20 units apart.
  The engine's numbers are kept: a sample is dry when the water is below its height + 0.01, the height map gives 0
  outside its data, coordinates are truncated like `ICoord3D`, at most 3000 steps. One fill finds one connected body
  of water.
- **The Water tool** (both clients' placement bar, "Water"): Area (right-click the points, the first again, Return or
  Close makes it; every point at the tool's height) or Fill (a right click traces one at the tool's height); the height
  field; the "?" of the tool, the fill and the height. With the tool the water areas' outlines are drawn, listed
  ("Water areas") and picked by a click, never the areas (WorldBuilder's water tool picks only water); the polygon
  trigger layer stays off (step 12's rule: `map_editor.water_areas_visible` = the layer, the polygon tool or the water
  tool). Dragging a water area's point keeps the water's height. A selected water area has a **Height** field
  (`water.height`). Picking another tool clears the previous tool's hint in the bar.
- **Store**: water areas are the polygon trigger tables of step 12 (`map_polygons` kind `water`, `map_polygon_points`
  with z, `map_water` drawn by the clients); `map_editor` gained `water_areas_visible`, `water_mode`, `water_height`
  (also in the agent's `GET /state` editor). Saved in the PolygonTriggers chunk with the water flag; a version 1 chunk
  that gets a water area is written as version 4.
- **Read side** (`WaterLocator`, `StoreTerrainReader`): `GET /map/terrain/at` names the water at a point, `GET
  /map/snapshot?layers=water` lists the water areas with the cells the pathfinder makes water (above, "Agent server").
- **The game**: `-testMapCells "x,y;x,y"` (with `-headless -testMap`, `Common/TestMap.h`) prints, after the logic CRC,
  one `TEST_MAP cell ...` line per point: the pathfinder's cell and type, the ground and the water there, whether a
  GROUND and a WATER locomotor may enter it. `scripts/qa/maps/run-editor-water-test-macos.sh` makes a sea on Tournament
  Desert through the agent server and checks it in the game.
- **UI checks**: `END Editor --ui-check-water <zh> <base> <map path> <out.txt>` (macOS, `macos/WaterCheck.swift`) and
  `END Editor.exe --ui-check-water <zh> <base> <map path> <out.txt>` (Windows, `UICheck.cs` `WaterScenario`).

```bash
A=http://127.0.0.1:47800
curl -s -X POST $A/command --data-binary $'water.area\tSea\t12\trect:0,0,800,600'
curl -s -X POST $A/command --data-binary $'water.fill\tLake\t1500,1800\t45'
curl -s -X POST $A/command --data-binary $'water.height\tSea\t14'
curl -s "$A/map/terrain/at?x=400&y=300"          # "water": {"name": "Sea", "height": 14, "underwater": true, ...}
curl -s "$A/map/snapshot?layers=water"           # the areas and their cells under water
```

Checked (04/12/2026):
- Core: `ctest` 197 test cases, 17616 assertions on this Mac (new `water_tests.cpp`: the parser and its refusals, the
  fill's trace on a fixture basin (21 points, between the samples where the water meets the walls) and thinned to 10,
  a basin open to the map's west edge (the outline runs on the edge), the locator's edges and overlaps; flow tests:
  `water.area` / `water.height` / `water.fill` write the flag and the height on every point, saved and read back, every
  step undone to the untouched bytes; the tool (area, fill, picking water only, leaving it); the read side's water at a
  point and cells under water; tool hints cleared).
- `--roundtrip-maps` 150 of 150 byte for byte.
- The game (macOS, this branch's build, headless): `run-editor-water-test-macos.sh` 15 passed, 0 failed: on Tournament
  Desert a sea at 71 over a clear 200 x 200 square (ground 40 to 66.25): in it `type=water`, under Sea at 71,
  `ground_locomotor=no water_locomotor=yes`; outside `type=clear`, `ground_locomotor=yes water_locomotor=no`; the
  editor's and the game's ground equal (40.063, 40.000); the snapshot counts 441 cells under water.
- macOS `--ui-check-water` in the gui-sandbox VM (Tournament Desert): 32 ok, 0 FAIL (a water area of 4 points at 24,
  raised to 29 and undone, a fill of 165 points at 24, picked by a click, the outlines gone with the Object tool).
- Windows (Parallels VM "Windows 11 (2)", the x64 app, MSVC): the core tests 196 passed (1 skipped); `--ui-check-water` 38 ok,
  0 FAIL (the same steps, and the water tool's hint gone with the Object tool); `--ui-check-polygons` still 52 ok, 0 FAIL.
  On that window's width the placement bar squeezed the Water tool's height field to nothing (it worked; the core's
  note took its place). Fixed (04/12/2026): the Windows bar has two rows like macOS's, the tools with undo, redo,
  save and the note, then the tool's options on a row of their own, its hint last and cut with an ellipsis (all of it
  in its tooltip); `--ui-check-water` checks the field's shown width (cut by every panel's layout clip) against what
  "159.375" needs, maximized, on the smallest window (1000 wide, the inspector shown), while drawing (the note long)
  and in Fill: 42 ok, 0 FAIL (the old bar: 3 FAIL, shown 0 wide); `--ui-check` 181 ok, `--ui-check-polygons` 52 ok,
  core tests 196 passed (1 skipped).
- The placement bar's first row on the smallest window (04/12/2026). Windows: the tools, the core's note and
  undo/redo/save were one row wider than the map column there (the Water segment cut, the actions not shown). Now
  `PlacementToolRow` keeps them on one line only when the tools and the actions fit side by side; otherwise the
  actions go to a line of their own under the tools with the note before them (cut with an ellipsis, all of it in
  its tooltip), and the tools wrap too when even they alone are wider. macOS had it worse: the bar's second row asked
  for about 1040 points, so the map column was pushed out of the window on both sides and the inspector off it. It
  now has the same two rows as Windows (`PlacementToolRowLayout`, which never asks for more width than it is
  offered; the tools as one segmented picker, or rows of three, then of two, whichever fits the bar's width), the
  tool's options on the second row. The choice is made from the bar's measured width (`onGeometryChange`) against
  the pickers' widths as AppKit draws them, never inside a layout pass: a `ViewThatFits` there picked another child
  for each size it was asked about (the window's minimum size asks with no width), so every Update Constraints pass
  changed the view tree and asked for another one; when a modal panel opened (Play settings > Choose…) AppKit gave up
  ("needing another Update Constraints in Window pass", NSGenericException) and the app ended (fixed 04/12/2026). `--ui-check-water` on both checks every tool and Undo, Redo and Save As shown whole (Windows: cut by
  no panel's layout clip nor the window; macOS: inside the map column and the window, and the map column inside the
  window), maximized and on the smallest window (macOS also with the map list shown). Against the old bars: Windows
  4 FAIL, macOS 5 FAIL. With the new ones: Windows `--ui-check-water` 60 ok, `--ui-check-polygons` 52 ok,
  `--ui-check` 181 ok, core tests 196 passed (1 skipped); macOS (gui-sandbox, a 1024 point screen)
  `--ui-check-water` 80 ok, `--ui-check-polygons` 47 ok.
- The macOS replay tests with this build: 10 of 10 (no change of the simulation).

Not done: rivers (owner: later), grid (wave) water, a fill's spacing in the clients, the water's look per area
(Water.ini, `map.ini`), the snapshot's other layers (their phases).

## What works (step 16: a new map, terrain phase T1; 04/12/2026)

Phase T1 of `docs/WORKDIR/planning/END-TERRAIN-EDITOR-DESIGN.md` ("T1 as built" there has every decision and number): a
map made from nothing, with the mouse or by text, that the game lists and plays as a skirmish map. The owner: "New Map is
the base of everything: you open a new map with a virgin palette and start sketching".

- **`map.new\t<name>\t<width>\t<height>\t<border>\t<base height>\t<texture>\t<start positions>[\treplace]`**
  (`core/src/new_map/`): width and height of the playable area and the border in cells (WorldBuilder's New dialog: the
  height map has width + 2 x border samples per row), the base height in world units (0..159.375, rounded to a step),
  a Terrain.ini type, 2..8 start positions. The core writes the chunks WorldBuilder writes, in its order and versions
  (`NewMapWriter` with `DataChunkWriter`): HeightMapData 4, BlendTileData 8 (one texture class, every cell its tile like
  `getTileNdxForClass`, the passability bits by the engine's rule), WorldInfo (`mapName` = `MAP:<letters of the name>`,
  GameData's weather), SidesList (neutral, PlyrCivilian, one `Skirmish<Faction>` per playable faction with its default
  team, empty scripts), ObjectsList with `Player_1_Start`..`Player_N_Start` on a ring (`NewMapBuilder`), PolygonTriggers
  with WorldBuilder's "Default Water" over the whole map at GameData's `WaterPositionZ`, GlobalLighting from GameData.ini
  (`GameDataReader`: never another map's), WaypointsList. It opens the map and saves it as
  `<user Maps>/<name>/<name>.endmap` with the name in map.str: the game's list shows "Name (N)". Refused: a name in use
  without `replace` (`error:map_exists`), a type Terrain.ini does not have (`error:unknown_texture`), no user Maps folder,
  a map over 1024 x 1024 with its border (width + 2 x border; `NewMapSize`, decision 7).
- **Start positions** (`StartPositionEditor`, one undo step each): `map.start\t<n>\t<x>,<y>` moves `Player_<n>_Start` or
  places the next number (the game counts from 1 up to the first one missing, so a gap is refused), inside the playable
  area; `map.starts\t<count>` (0..8) places the missing ones on the ring and removes those past the count. The map's
  players (the `teamStart<n>` owners), the editor's teams and the list name follow. Dragging a start waypoint moves it
  like any object.
- **The map-level check**: Save and Play of a map with fewer than two start positions add "Warning: ... not in the
  game's skirmish and multiplayer lists" to the note (kind `warning`, orange in both clients; Play also says it starts
  the map as a mission).
- **Both clients**: File > New Map… (⌘N on macOS, Ctrl+N on Windows): the name, the size (typed, or a preset of `GET
  /new_map`'s sizes), the border, the base height, the texture (Terrain.ini's types with their `Class`, "no building"
  for `RestrictConstruction`), the start positions; the Default Water, the sides and the lighting it gets are said, each
  setting with its "?" (`editor_terms`, subject `new_map`, read with the game). Create sends `map.new`; the window shows
  the new map in the Maps mode. The same name again offers Replace.

```bash
A=http://127.0.0.1:47800
curl -s $A/new_map                                   # the defaults and the size presets
curl -s "$A/terrain/textures?search=sand"            # Terrain.ini's types
curl -s -X POST $A/command --data-binary $'map.new\tStrait\t300\t240\t30\t10\tAsphaltType1\t4'
curl -s -X POST $A/command --data-binary $'map.start\t2\t2400,600'
curl -s -X POST $A/command --data-binary $'map.starts\t2'
curl -s $A/map/properties                            # "list_name": "Strait (2)"
```

Checked (04/12/2026):
- Core: `ctest` 205 test cases, 18026 assertions on this Mac (new `new_map_tests.cpp`: `DataChunkWriter` against the
  reader, GameData.ini read like the engine, the commands and their refusals, the sizes, the ring, every chunk of a new
  map read back with no warnings (versions, terrain, tiles, sides, teams, waypoints, the Default Water, lighting, the
  same bytes twice); flows through the C ABI: `map.new` saved, opened, listed, refused, replaced; `map.start` /
  `map.starts` with undo; Save warning with one start position; `water.height` on the Default Water; the agent's
  requests, router and JSON).
- Real game data: `--roundtrip-maps` 150 of 150 byte for byte; `--new-map-sizes`: 100 to 1285 cells per side, the
  .endmap 0.35 to 16.6 MB (terrain plus 114 to 129 KB), a new map opened with 0 warnings.
- Largest size (04/12/2026, decision 7): core tests (964 with border 30, 624 with border 200 accepted; one more refused).
- The game (macOS, headless): `scripts/qa/maps/run-editor-new-map-test-macos.sh` 15 passed, 0 failed: through the agent
  server only, `map.new` EditorNewMap (120 x 100, border 30, AsphaltType1, 4 start positions), the read side (list name
  "EditorNewMap (4)", the 15 sides and 4 start owners, the Default Water at 7 over dry ground, 180 x 160 samples, no
  cliff), a refused second `map.new`, `map.start`; then `-testMap -testMapAI 3`, 300 frames: `TEST_MAP map_name ...
  name='EditorNewMap (4)'`, `TEST_MAP start ... mode=skirmish positions=4 ... ai=3`, `TEST_MAP ok frames=300
  mode=skirmish players=7 ... objects=11 local_objects=2` (the AI players own the rest), `logic_crc frame=300
  crc=F970026E`.
- macOS (gui-sandbox VM): `--ui-check-new-map` 38 ok, 0 FAIL (the sheet from File > New Map… with ⌘N, the defaults,
  four "?" popovers with the core's help, 120 x 100, border 20, 12.5 typed, AsphaltType2 and 4 start positions chosen,
  Create: the map saved, shown in the Maps mode at 160 x 140 samples and 12.5 with four start labels, start 1 dragged
  and undone, Replace offered); `--ui-check-water` 84 ok; `--ui-check` 174 ok, 0 FAIL up to Play settings > Choose…,
  where the app stops (below).
- Windows (Parallels VM "Windows 11 (2)", MSVC x64): core tests 204 passed (1 skipped), `--ui-check-new-map` 34 ok,
  `--ui-check-water` 62 ok, `--ui-check` 181 ok, 0 FAIL each.
- Found and fixed the same day: in the gui-sandbox VM the macOS `--ui-check` stopped at Play settings > Choose… (the
  app panel run from the settings popover): AppKit raised "The window has been marked as needing another Update
  Constraints in Window pass..." and the app ended. Cause: the placement bar's `ViewThatFits` (ff36547de) chose the
  tools' rows inside the layout, a different child for each proposed size, so the window's constraint passes never
  settled. Without it (the rows of three always) the check ran through; with it and without the bar's custom layout it
  still crashed. The bar now picks its rows from its measured width. After the fix (gui-sandbox, 1024 point screen,
  the game app END.app of 02/12): `--ui-check` 202 ok, 0 FAIL (through Play, Choose… and Other Location…),
  `--ui-check-water` 84 ok, `--ui-check-new-map` 38 ok, `--ui-check-polygons` 48 ok, 0 FAIL each.

Not done: the same game run on Linux and Windows to compare the `logic_crc` lines (only macOS was run); the editor's
speed on the largest sizes; resizing a map (T6).

## What works (step 17: the heights, terrain phase T2; 05/12/2026)

Phase T2 of `docs/WORKDIR/planning/END-TERRAIN-EDITOR-DESIGN.md` ("T2 as built" there has every decision and number): the
ground's heights, with the mouse or by text, as WorldBuilder's height tools change them. Works on any map.

- **What a height is in the engine.** HeightMapData: a byte per sample (0..255), a sample every 10 world units, a step of
  0.625 world units, so the ground is 0 to 159.375 high. The passability bit of a cell (BlendTileData) is what the game's
  pathfinder uses (`CELL_CLIFF`); WorldBuilder's `setHeight` sets it from the heights for the four cells around every sample
  it changes: a cell is a cliff when its corners differ by more than 9.8 world units. The editor does the same on every
  sample a tool sets (the owner's decision 4), and an object's height is above the ground, so objects follow it.
- **The tools** (`core/src/heights/`, the placement bar's **Heights** tool on both clients; `terrain.tool\t<raise|lower|
  plateau|smooth|ramp>`): **Raise** / **Lower** (WorldBuilder's mound and dig: the strength more or less under the brush,
  every 60 ms while the mouse is held), **Plateau** (its brush tool: the ground pulled to a height, never back past what the
  stroke made), **Smooth** (its feather tool: towards the average around each sample, by a rate), **Ramp** (press at one end,
  release at the other: a straight slope between the ground's heights there). The brush is round or square, its width and
  feather in world units (whole samples, 1..51 and 0..20; the defaults are WorldBuilder's: 30 wide, feather 30, strength
  1.875, plateau 10, rate 2, radius 1, ramp 40 wide): `terrain.brush\t<round|square>\t<width>\t<feather>`,
  `terrain.strength\t<0.625..13.125>`, `terrain.target\t<height>`, `terrain.smoothing\t<rate 1..10>[\t<radius 1..5>]`,
  `terrain.ramp_width\t<width>`. A stroke (press, drags, release) is **one undo step**. The brush is drawn on the ground
  under the cursor (its full part and its feather), the ramp's band while it is dragged. Each setting has its "?"
  (`editor_terms`, subject `terrain`).
- **Shape commands** (what an AI uses; one undo step each; a shape is `disc:x,y,radius`, `rect:x0,y0,x1,y1`,
  `polygon:x,y;x,y;x,y...` or `path:width;x,y;x,y...`, world units):
  `terrain.height\t<shape>\t<set|raise|lower|at_least|at_most>\t<value>[\t<feather>]` (`at_least` raises an island without
  cutting its hills, `at_most` digs a sea bed without filling its valleys), `terrain.smooth\t<shape>\t<strength 0..1>[\t
  <radius>]`, `terrain.ramp\t<x0>,<y0>[,<z0>]\t<x1>,<y1>[,<z1>]\t<width>` (an end without a height is at the ground),
  `terrain.heights\t<x0>,<y0>\t<spacing>\t<columns>\t<rows>\t<values>` (a grid of heights, row by row from the south,
  interpolated onto the samples: a coarse relief in one call). The note (and the command's answer) says how many samples
  changed, by how much, and how many cells became impassable or passable. Everything is computed in integers, so the same
  commands give the same bytes on every platform.
- **The view** follows every change, undo and redo: the core builds again only the terrain chunks over the changed samples
  (`EditorCore::refreshTerrainView`, `TerrainChunkBuilder`) and gives them the map row's new `terrain_revision`; the clients
  read and upload only those rows (`map_terrain.revision > ` the last they had) and the heights. The objects there are
  written again at their height above the new ground. (Before T2 a terrain undo left the view's chunks as they were.)
- **Read side**: `GET /map/snapshot?layers=heights,passability[&grid=<cells>][&region=x0,y0,x1,y1]` (the heights per block:
  lowest, mean, highest; the passability as rows of `.` clear, `#` cliff, `~` water, south first, and the cells of each),
  `GET /map/terrain/at` (the ground, the stored bit and the rule's), `GET /map/terrain` (the counts of cliff cells), the
  tool's settings in `GET /state`'s editor.
- **UI checks**: `END Editor --ui-check-heights <zh> <base> <map path> <out.txt>` (macOS, `macos/HeightsCheck.swift`) and
  `END Editor.exe --ui-check-heights ...` (Windows, `UICheck.cs`); `--perf` has a **brush** scenario (a 3 s Raise stroke).
- **The game**: `scripts/qa/maps/run-editor-heights-test-macos.sh [GeneralsXZH.app]`: a map made with `map.new` and the shape
  commands only (hills, a wall with sharp sides, a ramp onto it, a grid relief), then `-testMap -testMapCells`: the
  pathfinder's cells are what the editor said.

```bash
A=http://127.0.0.1:47800
curl -s -X POST $A/command --data-binary $'terrain.height\tdisc:1500,1500,300\tat_least\t25\t200'   # an island
curl -s -X POST $A/command --data-binary $'terrain.height\tpath:400;0,2200;1600,1900;3200,2100\tat_most\t0\t300'
curl -s -X POST $A/command --data-binary $'terrain.ramp\t900,500\t1100,500,40\t60'
curl -s -X POST $A/command --data-binary $'terrain.heights\t0,0\t500\t3\t2\t10,20,30,15,25,35'
curl -s "$A/map/snapshot?layers=heights,passability&grid=20"
```

Checked (05/12/2026):
- Core: `ctest` 215 test cases, 20524 assertions on this Mac (new `heights_tests.cpp`: the commands and their refusals,
  WorldBuilder's falloff in integers, a fixture stroke's exact heights (raise: +4 steps on the center and its four
  neighbours, +2 on the diagonals), the cells between raised samples and flat ground becoming cliffs and every cell's bit
  by the rule, a painted bit inside the brush recomputed and one outside kept, clamping at 0 and 255, plateau, smooth,
  ramp (exact steps along it), the shape commands' modes, feather, polygon, path and grid, a 30-sample stroke as one undo
  step and its undo back to the same HeightMapData and BlendTileData bytes; the flow through the C ABI: the press raises
  at once, one step at the release, the view's chunk and the tree's z follow, undone to the untouched bytes, the ramp
  tool's drag, the agent's heights and passability layers).
- Real game data: `--roundtrip-maps` 150 of 150 byte for byte; `--edit-maps`: `-- terrain: 150 of 150` (a raise stroke,
  a lower one where the ground is high, in one undo step, undone to the map's bytes) and `-- edits: 149 of 150`: MD_GLA05
  fails its map-name step when it was saved before (below).
- The game (headless): `run-editor-heights-test-macos.sh` 18 passed, 0 failed: the wall's side `type=cliff
  ground_locomotor=no`, its top `type=clear ground_z=40`, the ramp and the hill clear, `TEST_MAP ok`, `logic_crc frame=300
  crc=AC9C97B2`, twice the same. The same map (copied from the run) on Linux x86_64 (casablanca, the Linux build of
  fork/master 2a043dd in the builder image): the same four cells and `crc=AC9C97B2`.
- macOS (gui-sandbox VM, Tournament Desert): `--ui-check-heights` 28 ok, 0 FAIL (a stroke raised the ground under the
  press from 14.375 to 19.375, 712 samples, one step, 4 of 99 chunks built again, 46 objects followed; ⌘Z back; plateau;
  smooth; a ramp; three ⌘Z back to 14.375); `--ui-check` 202 ok (with the game app `~/end-apps/END.app`; with the old
  `~/generalszh-test/GeneralsXZH.app` of 18/11 its three Play checks fail: that app has no `TEST_MAP` line),
  `--ui-check-water` 90 ok (the Heights tool shown whole too), `--ui-check-new-map` 38 ok, `--ui-check-polygons` 48 ok.
- `--perf` (gui-sandbox, Tournament Desert, a brush 100 wide): the 3 s Raise stroke changed the ground 31 times (the
  60 ms of MoundTool allow 50), 28 of 99 chunks built again; display frames p50 16.7 ms, no missed vsync; the map view
  40.6 fps, p99 208 ms, max 404 ms. The first build drew a terrain change only with the next object batch and read every
  chunk's blobs to find the new ones (6.7 fps, 5 changes): fixed (the renderer redraws, `map_terrain.revision` is indexed).
- Windows (Parallels VM "Windows 11 (2)", MSVC x64, the checks run in the logged-in session with `prlctl exec
  --current-user`): core tests 215 passed; `--ui-check-heights` 44 ok, 0 FAIL (the stroke raised 14.375 to 19.375 in one
  step, 5 of 99 chunks built again, 53 objects followed; Ctrl+Z back; plateau, smooth, ramp; three undos back);
  `--ui-check-water` 64 ok, `--ui-check-new-map` 34 ok, `--ui-check` 181 ok. The Windows client has no `--perf`. Not run:
  the game on Windows (the VM has no Windows game build; the gaming PC was off), so the CRC is compared on macOS and Linux
  only.

Found, not fixed (not of T2): a map.str label that starts with `;` (MD_GLA05 has `;Military Briefing:String_1`) is written
back as it is, so after a save the next `map.str.set` gives its text to that entry instead of making a new one.

Not done: batches (`POST /commands`, the owner's decision 10: undo per batch) and `GET /map/changes`; the heights per chunk
(the map row's heights blob is written whole after each change) and a byte cap on the undo history (design 5.2, 5.3); a
`--perf` threshold.

## What works (step 18: the textures, terrain phase T3; 05/12/2026)

Phase T3 of `docs/WORKDIR/planning/END-TERRAIN-EDITOR-DESIGN.md` ("T3 as built" there has every decision): the ground's
textures, with the mouse or by text, as WorldBuilder's texture tools paint them. Works on any map with BlendTileData.

- **What a texture is in the engine.** A TerrainType of Terrain.ini (its TGA cut into 64-pixel tiles, at most 10 x 10); the
  map's BlendTileData lists the classes it uses and gives every cell a quarter of a tile (a tile covers 2 x 2 cells), and
  can lay a second and a third texture over a cell with an alpha ramp (blend tiles; the third is a 3-way blend, GameData's
  `Use3WayTerrainBlends`). `RestrictConstruction` is gameplay: nothing can be built over such a cell.
- **The tools** (`core/src/textures/`, the placement bar's **Textures** tool on both clients; `terrain.tool\t<paint|fill|
  eyedropper|blend>`, `terrain.texture\t<class>`): **Paint** (WorldBuilder's Tile / Big Tile: every cell under the brush, the
  height tools' brush shape and width; the release blends the edges outward like its Auto Edge Out; a stroke is one undo
  step), **Fill** (its flood fill: the region keeps its blends, the blends of the old texture around it turn to the new one),
  **Eyedropper** (the texture under the cursor becomes the one to paint with), **Blend** (Auto Edge Out: the clicked region's
  edges blended outward). The palette lists Terrain.ini's types under their `Class` with swatches; those without an image and
  the BlendEdges ones are greyed. Every tool and term has its "?" (`editor_terms`, subject `terrain`; each type's `help`).
- **Commands** (what an AI uses; one undo step each): `terrain.paint\t<shape>\t<class>[\t<auto|none>]` (the cells whose middle
  is in the shape; `none`: no blending), `terrain.fill\t<x>,<y>\t<class>[\treplace]` (`replace`: every cell of that texture on
  the map), `terrain.blend\t<x>,<y>`. A texture Terrain.ini lacks is refused at once (`error:unknown_texture`).
- **Limits**: a texture new to the map is refused with a note when the map would pass 1024 tiles, 256 classes or the engine's
  terrain texture (31 x 31 tiles); when the 16192 blend tiles would run out the tables are optimized and the edit tried again,
  else refused. Nothing changes on a refusal. **Before a refusal** (05/12/2026): the palette's line "Terrain texture: N% used"
  with a bar and its "?" is the share of the engine's terrain texture (8192 x 8192) the map's textures take as the engine
  packs them (each placed class with its padding, `TextureAtlasFit::place`); a texture the map could not take now is greyed,
  "doesn't fit" with the reason in its tooltip and "?" (still choosable: Fill with replace can swap it in). The core measures
  it with the code that refuses (`TextureUsageMeter`; `map_texture_usage`, `map_texture_refusals`, written with the terrain
  rows); when the tiles, the classes or the blend tiles are nearer to full, the line's "?" names that limit.
- **Saving**: after a texture edit the map is written with its tables optimized (WorldBuilder's optimizeTiles: classes in
  order of use, unused and identical blend tiles dropped); the open document keeps its own numbering (undo stays valid).
- **The view**: a texture new to the map makes the core build the terrain texture again (`map_textures` "terrain", the map
  row's `atlas_revision`) and every chunk; the clients upload the atlas again. Other edits rebuild only the chunks touched.
- **Read side**: `GET /map/snapshot?layers=textures`, `GET /map/terrain/at` (base, blend and extra blend classes,
  RestrictConstruction), `GET /terrain/textures` (tiles, color, help, the open map's cells, `fits` / `refused_by`, and
  `usage`: the terrain texture's `atlas_percent`, slots and area, `source_tiles`, `texture_classes`, `blend_tiles`, the
  `closest_limit`), the texture in `GET /state`.
- **Checks**: core `textures_tests.cpp`; `--edit-maps` paints a stroke on every map and undoes it; `--ui-check-textures` on
  both clients; `--perf` has a **paint** scenario (macOS); the game: `scripts/qa/maps/run-editor-textures-test-macos.sh`.

```bash
A=http://127.0.0.1:47800
curl -s -X POST $A/command --data-binary $'terrain.paint\tdisc:300,500,150\tGrassType1'
curl -s -X POST $A/command --data-binary $'terrain.paint\tpath:40;100,900;1100,900\tAsphaltType2\tnone'
curl -s -X POST $A/command --data-binary $'terrain.blend\t600,900'
curl -s -X POST $A/command --data-binary $'terrain.fill\t850,250\tSandType2'
curl -s "$A/map/snapshot?layers=textures&grid=10"
```

Checked (05/12/2026):
- Core: `ctest` 226 test cases on this Mac, MSVC x64 (Windows VM) and GCC 15 (the Linux builder image); new
  `textures_tests.cpp`: the commands and refusals, getTileNdxForClass, every blend shape (horizontal, vertical, both
  diagonals, the long diagonal, inverted), identical records reused, autoBlendOut's ring of 16 blended cells around a block,
  the "corner funny blend", a nearly surrounded cell joining the region, 3-way blends (and without them), each limit refused
  with nothing changed, optimizeTiles (order of first use, unused and duplicate records gone, the look kept, idempotent),
  Fill (blends kept and turned, replace, the class swap and its refusal), repairs dropped, the brush's cells, a paint
  command and a stroke as one undo step each, undone to the same BlendTileData bytes, a stroke off the map leaving no step.
- Real game data: `--roundtrip-maps` 150 of 150 byte for byte; `--edit-maps`: `-- paint: 150 of 150` (a paint stroke in one
  undo step, undone to the map's bytes; 0 refused), `-- terrain: 150 of 150`, `-- edits: 149 of 150` (MD_GLA05, the known
  map.str label of step 17).
- The game (headless): `run-editor-textures-test-macos.sh` 20 passed, 0 failed (paint, road, blend, fill, undo/redo, read
  side, saved optimized and read back the same, `TEST_MAP ok`); the same map: `logic_crc` **96E79100 on macOS, Linux
  x86_64 (casablanca, the Linux build of 997b124) and Windows** (the Parallels VM, `scripts/qa/windows-vm/run-test-map.sh`).
- How it looks: `--map-snapshot` (gui-sandbox) of the painted map, top-down and close, next to Tournament Desert: soft alpha
  edges one cell wide with the cell-sized scallop of WorldBuilder's blends, no seams, no wrong or placeholder tiles (compared
  by eye in the same renderer, which draws the engine's per-corner weights; no in-game screenshot).
- macOS (gui-sandbox VM, Tournament Desert): `--ui-check-textures` 50 ok, 0 FAIL (a stroke of AsphaltType2 under the press,
  one step, 125 cells blended, the atlas made again and uploaded once; ⌘Z back with the classes and the atlas; Eyedropper;
  Fill 3343 cells and ⌘Z; Blend; every "?"); `--ui-check-heights` 27 ok; `--ui-check-water` 96 ok.
- Windows (Parallels VM, MSVC x64): `--ui-check-textures` 63 ok, `--ui-check-heights` 45 ok, `--ui-check-new-map` 34 ok.
- `--perf` paint (gui-sandbox, a 3 s drag of a texture new to the map): 30 ground changes, one undo step, the release's
  blends shown 64 ms later; but the first press makes the atlas and all 99 chunks again, about 1 s of the core queue (the
  map view's longest frame 1013 ms, 12.3 fps over the run). Painting with a texture the map has rebuilds only the chunks
  touched (as the brush: 8 of 99).

Not done: the atlas is built again whole (and every chunk) when a texture is new to the map or such a step is undone (an
atlas that keeps its layout and grows in place would avoid it, design 5.4); cliff texture coordinates of flat cells next
to stretched cliffs while painting (`updateFlatCellForAdjacentCliffs`, T5); custom blend edges (decision 8).

## What works (step 19: passability and cliff textures, terrain phase T5; 05/12/2026)

Phase T5 of `docs/WORKDIR/planning/END-TERRAIN-EDITOR-DESIGN.md` ("T5 as built" there has every decision): which cells the
game's pathfinder treats as cliffs, painted by hand or by text, and cliff textures stretched along steep slopes, as
WorldBuilder makes them.

- **What passability is in the engine.** One bit per cell in BlendTileData: set, the cell is a cliff for the pathfinder
  (`CELL_CLIFF`, it also grows one cell around it): no ground unit enters it, nothing is built on it. The game reads the
  stored bit; a height edit sets the bits of the cells it touches by the engine's rule (a corner more than 9.8 world units
  above another), so a painted wall under a height stroke goes back to the rule.
- **The Passability brush** (`core/src/passability/`, the Textures tool's **Passability** on both clients;
  `terrain.tool\tpassability`, `terrain.passability_mode\t<passable|impassable>`): WorldBuilder's tile tools with "Painting
  pathing info": every cell under the brush (the shared brush's shape and width) becomes impassable or passable, whatever its
  slope. A stroke is one undo step.
- **The overlay**: every impassable cell drawn red (the stored bits, what the game uses), while the Passability brush is the
  tool and, for the other tools, with the view's **Passability** switch (`terrain.passability_overlay\t<1|0>`). The core
  writes each chunk's impassable triangles (`map_terrain.impassable_indices`); the clients draw them over the ground.
- **Cliff texture** (the Textures tool's **Cliff texture**, `terrain.tool\tcliff_texture`; `terrain.cliff_texture\t<x>,<y>`):
  WorldBuilder's cliff mode of the flood fill (doCliffAdjustment): from the clicked cell every steep cell of its texture gets
  texture coordinates stretched along its slope, joined to its neighbours, and the flat cells beside them are matched. A
  cell painted with a brush one cell wide, and every blend, joins the stretched cells next to it (WorldBuilder's
  updateFlatCellForAdjacentCliffs).
- **Commands** (what an AI uses; one undo step each): `terrain.passability\t<shape>\t<auto|passable|impassable>` (the cells
  whose middle is in the shape; `auto`: the engine's rule from heights), `terrain.cliff_texture\t<x>,<y>`. A command that
  changes nothing leaves no step.
- **Read side**: `GET /map/terrain/at` (`cliff`, `cliff_from_heights`, `cliff_texture_class`), the snapshot's passability
  layer with `painted_cells`, the brush's mode and the overlay in `GET /state`; every term's "?" (`editor_terms`, subject
  `terrain`).
- **Checks**: core `passability_tests.cpp`; `--edit-maps` paints a Passability stroke on every map and undoes it;
  `--ui-check-passability` on both clients; the game: `scripts/qa/maps/run-editor-passability-test-macos.sh`.

```bash
A=http://127.0.0.1:47800
curl -s -X POST $A/command --data-binary $'terrain.passability\trect:580,100,610,900\timpassable'   # a wall on flat ground
curl -s -X POST $A/command --data-binary $'terrain.passability\trect:880,470,960,530\tpassable'     # a gap in a cliff
curl -s -X POST $A/command --data-binary $'terrain.cliff_texture\t895,300'
curl -s "$A/map/snapshot?layers=passability&grid=10"
```

Checked (05/12/2026):
- Core: `ctest` 232 test cases on this Mac (21806 assertions) and MSVC x64 (Windows VM); GCC 15 (the Linux builder image):
  every passability and cliff test passes (the failures there are of the copied tree: no `scripts/` for the Hormuz trigger
  set, process tests in a container). New `passability_tests.cpp`: the commands and refusals, a painted wall's bits in
  BlendTileData version 8's rows (across a byte), `auto` back to the rule, passable on a steep slope, the brush's stroke
  one undo step (and none when nothing changed), the overlay's triangles, doCliffAdjustment's coordinates on a fixture
  wall worked out by hand (the same on the three compilers), the neighbours joined across the texture's wrap, the flat
  cells matched, a single painted tile joining them, every edit undone to the same bytes.
- Real game data: `--roundtrip-maps` 150 of 150 byte for byte; `--edit-maps`: `-- passability: 150 of 150`, `-- paint:
  150 of 150`, `-- terrain: 150 of 150`, `-- edits: 149 of 150` (MD_GLA05, the known map.str label of step 17).
- The game (headless): `run-editor-passability-test-macos.sh` 28 passed, 0 failed: the painted wall `type=cliff
  ground_locomotor=no` on flat ground, 50 west and 60 east of it `type=clear`, the gap painted passable on the steep wall
  `type=clear`, the steep wall beside it `type=cliff`, `TEST_MAP ok`; the same map: `logic_crc` **0665B663 on macOS, Linux
  x86_64 (casablanca, the Linux build of bcfe8a7) and Windows** (the Parallels VM, the CI build of 2a043dd), the same
  five cells on each.
- macOS (gui-sandbox VM, Tournament Desert): `--ui-check-passability` 57 ok, 0 FAIL (a stroke made 27 cells impassable
  in one step, 54 overlay triangles in the chunk, the view red under it; ⌘Z gave `cell_cliff_state` back byte for byte;
  Passable on a steep cell and ⌘Z; the switch; Cliff texture stretched 11 cells in one step, ⌘Z back); `--ui-check-textures`
  50 ok.
- Windows (Parallels VM, MSVC x64): `--ui-check-passability` 65 ok, 0 FAIL (the stroke 104 cells, the middle 100 % red;
  Ctrl+Z byte for byte; Passable on a steep cell; the switch; Cliff texture over 332 cells and its undo);
  `--ui-check-textures` 63 ok.

Not done: a 3D look at the stretched cliff textures next to WorldBuilder's (the coordinates are checked by numbers only);
WorldBuilder's slope-angle view of impassable areas (the overlay shows the stored bits, decision 4).

## What works (step 20: the Linux client; 10/12/2026)

`Editor/linux/`, a native gtkmm-4 client, the third next to the macOS and Windows ones, with their structure: the same C
ABI commands, the same store read, the same views.

- **The core**: `CoreLibrary` (the C ABI), `CoreQueue` (the core's own thread: every send, update and store read
  there, update after update while the core has work, a read at most every 100 ms meanwhile, the agent server's 20 ms
  ticks), `StoreReader` (read-only sqlite_orm storage of the core's `storage.h`), `StoreChanges` (only what changed
  goes to the UI thread, through a `Glib::Dispatcher`), `EditorModel` (what the store says, `changed` with a
  `ChangeSet`). The client checks at start that its SQLite is the core's pinned one.
- **The window**: a header bar (the menu with File, Edit and Map and the other clients' shortcuts with Ctrl for ⌘, the
  Objects/Maps mode, the status, Play and Play Settings), the Maps mode (the map list with search; the map, Triggers and
  Legacy scripts panes; the placement bar; the display switches; the inspector or the polygon trigger panel) and the
  Objects mode (sides, the searchable and sortable objects table, the model preview with its animations, the map's own
  objects panel with every mapobj.* edit).
- **The map view** (`src/render/map_renderer.cpp`, OpenGL 3.3 core): terrain with its three blended textures and the
  playable area, the passability overlay, water, instanced models with the owner's color and ColorTint, markers,
  links, selection boxes, the tools' brush and ramp, polygon triggers; uploads only what changed (chunks built again,
  a new terrain texture, the models that loaded). The view is opaque to GTK's compositor (alpha writes masked): GTK
  composites a GL area with its alpha, and see-through parts showed the window behind them (pale shrubs).
- **Input** (`src/views/map_view.cpp`): the other clients' commands: `map.press`/`drag`/`release` with the ground
  point, the objects under the cursor, the pick radius and the modifiers (Ctrl sent as `cmd`), `map.click_right`, the
  rubber band's objects, the camera moved by the core's gesture, the wheel zooming at the cursor, Delete, Esc, Enter,
  `[ ] { }`. The middle button turns the camera like Alt-drag (window managers often take Alt-drag).
- **Every tool**: Object (the picker), Waypoint, Road, Bridge, Polygon Trigger, Water, Heights (Raise, Lower, Plateau,
  Smooth, Ramp), Textures (Paint, Fill, Eyedropper, Blend, Cliff texture, Passability) with the texture palette and the
  terrain texture's use; every engine term with the core's "?".
- **Triggers** (the WPF pane's set): the tree with the run order, the flags, comments, the Lines view (phrases with
  argument links, the function picker, drag to move, turn off, delete; section icons), the Text view colored by the
  core's tokens (`end_editor_trigger_tokens`) with Apply and the errors at their line and column, variables, the last
  test play's errors. **Legacy scripts** (read-only), **Map Properties** (mapName, WorldInfo, map.str), **New Map**,
  **Save** / **Save As** (the user Maps folder, Replace, Other Location), **Open Map File**, **Play** and its settings.
- **Light and dark** follow the system: the XDG desktop portal's `org.freedesktop.appearance color-scheme` (GNOME, KDE,
  the Flatpak sandbox), else GNOME's `org.gnome.desktop.interface color-scheme`, live (`src/theme/`).
- **Folders**: the game data from the last folder, `~/GeneralsX/GeneralsZH` or Steam's libraries (native, Flatpak and
  snap Steam, `libraryfolders.vdf`); the user Maps folder where the Linux game looks (`$XDG_DATA_HOME/GeneralsX/
  GeneralsZH/Maps`; inside the editor's Flatpak the END Flatpak's data folder).
- **Shipping**: a Flatpak of its own, `studio.fnc.END.Editor` (`flatpak/studio.fnc.END.Editor.yml`, the GNOME 51
  runtime with the gtkmm bindings built in), as the macOS and Windows editors are apps next to the game; its Play
  starts the END Flatpak on the host (`flatpak/end-editor-play.sh`, `flatpak-spawn --host`).
- **Checks**: `end_editor_linux_tests` (Catch2, no display: commands and numbers, the scene and the camera, the game
  folders, and the model against the real core with the core tests' fixtures: a game, a map, placements, undo,
  heights, polygon triggers, triggers, scripts, properties, objects and the preview); `end-editor --ui-check <zh>
  <base> <map> <out.txt>` drives the real window (src/views/ui_check.cpp, 57 checks); `--play-check <zh> <base> <map> <out.txt>` presses Play and
  reports what the core started and the game's first output; `--screenshot <zh> <base> <map>
  <out.png> [--size WxH] [--look x y distance yaw pitch] [--pane ...] [--trigger ...] [--script ...] [--dialog ...]
  [--object ...]` draws the whole window into a PNG. CI: `.github/workflows/editor-linux.yml` (casablanca, the Ubuntu
  24.04 container: build, tests, the UI check and the light and dark screenshots on Hormuz as the run's artifact; the
  Flatpak on dispatch).

Checked (10/12/2026, casablanca, Ubuntu 24.04 container, GCC 14, Xvfb with Mesa's llvmpipe): the client's tests pass;
`--ui-check` on Straight to Hormuz 57 ok, 0 FAIL, the trigger and map-object dialogs clicked through (it found Save
As sending a mangled `map.save_as`, fixed); the window
on Hormuz in the light and the dark theme looks like the macOS and Windows clients' (978 objects, 79 models, the four
start labels, the strait's water); the Triggers, Legacy scripts and Objects panes, Map Properties and New Map shot and
looked at. The Flatpak: built with flatpak-builder on GNOME 51 (GTK 4.24; a 6.4 MB bundle), installed and run with
`flatpak run studio.fnc.END.Editor --screenshot ...` in a container under Xvfb: the same window, light and dark; with
the END Flatpak of the 0.1.0 release installed next to it, `--play-check` on Hormuz: Play ran `end-editor-play.sh` and
the END Flatpak started on the host ("END 0.1.0 (60eb95c4d)", the archives and the test map mounted). The website's
pictures (`website/src/img/editor/linux-*.webp`) are the window at 1024 x 681 points like the other clients', at
twice the scale. A new map's ground, textures and models are uploaded on a thread of their own with a second GL
context of the display (`src/render/gpu_uploader.cpp`; `END_EDITOR_GL_UPLOAD_THREAD=0` keeps them on the UI thread).

Not done (compared with the other clients): the Linux UI check walks each feature and dialog once, not the other
clients' long per-feature scenarios (`--ui-check-triggers`, `--ui-check-mapobjects`, ...); no `--perf`; the model
preview has no GIF export (macOS has).

## Test coverage

Every user-facing feature and what checks it. Keep this table when adding a feature.

- **core**: `ctest --test-dir build/editor-core` (`core/tests/*.cpp`; `map_flow_tests.cpp` drives user
  flows through the same commands the client sends and reads the store like the client).
- **maps**: `end-editor-cli <zh> --base <base> --roundtrip-maps <dir>` / `--edit-maps <dir>` /
  `--reencode-terrain` over all 150 maps of the game's archives (real game data).
- **game**: `scripts/qa/editor/run-play-smoke-macos.sh`: the game (headless, `-testMap`) starts every map
  saved by the editor, untouched and edited.
- **ui-scripts**: `END Editor --ui-check-scripts <zh> <base> <campaign map> <search text> <multiplayer map> <map without scripts> <out.txt>`
  (`macos/ScriptsCheck.swift`) in the gui-sandbox VM, real input like **ui**; **Windows ui-scripts**:
  `END Editor.exe --ui-check-scripts <zh> <base> <campaign map path> <search text> <multiplayer map path> <path of a map without scripts> <out.txt>`
  (`UICheck.cs`, `ScriptsScenario`).
- **ui-mapprops**: `END Editor --ui-check-map-properties <zh> <base> <map path> <saved .endmap> <out.txt>`
  (`macos/MapPropertiesCheck.swift`) in the gui-sandbox VM, real input like **ui**; **Windows ui-mapprops**:
  `END Editor.exe --ui-check-map-properties` with the same arguments (`UICheck.cs`, `MapPropertiesScenario`).
- **ui-triggers**: `END Editor --ui-check-triggers <zh> <base> <map path> <saved .endmap> <out.txt>`
  (`macos/TriggersCheck.swift`) in the gui-sandbox VM, real input like **ui** (the map is opened and saved
  through the model); **Windows ui-triggers**: `END Editor.exe --ui-check-triggers` with the same
  arguments (`UICheck.cs`, `TriggersScenario`: UI Automation, the real mouse for the drag).
- **ui-trigger-colors** (macOS): `END Editor --ui-check-trigger-colors <zh> <base> <map path> <out.txt>`
  (`macos/TriggerColorsCheck.swift`) in the gui-sandbox VM, on a map with END triggers (Straight to Hormuz): none
  of its triggers, categories and variables is purple, the tree draws a trigger plain; an object the map changes is
  still purple in the Objects table; both shot in the light and the dark appearance. 08/12/2026, gui-sandbox VM,
  Straight to Hormuz: 15 ok, 0 FAIL (6 triggers, 2 categories, 2 variables plain; EndShipBattleship purple);
  `--ui-check-triggers` on Tournament Desert 143 ok, 0 FAIL.
- **ui-mapobj**: `END Editor --ui-check-mapobjects` in the gui-sandbox VM (step 9), real input like **ui**.
  **Windows ui-mapobj**: `END Editor.exe --ui-check-mapobjects` (the same scenario, UI Automation and
  posted messages) in the Windows VM.
- **ui-newmap**: `END Editor --ui-check-new-map <zh> <base> <name> <out.txt>` (`macos/NewMapCheck.swift`) in the
  gui-sandbox VM, real input like **ui**; **Windows ui-newmap**: `END Editor.exe --ui-check-new-map` with the same
  arguments (`UICheck.cs`, `NewMapScenario`).
- **linux**: `end_editor_linux_tests` (`Editor/linux/tests`) and `end-editor --ui-check` (`Editor/linux/src/views/
  ui_check.cpp`, step 20) in the Ubuntu 24.04 container under Xvfb: the game, the pinned SQLite, the map with its
  models and start labels, select and drag a waypoint, Edit > Undo, a Raise stroke and its undo, the texture palette,
  the Passability brush and its overlay, the polygon trigger layer and panel, the object picker placing an object,
  Save As, Play, a trigger's text applied and undone, folding a trigger category, the argument, new line and variables
  windows, the Legacy scripts, a map.str entry, the Objects mode's model, Copy to This Map and the button and object
  windows of the map's own objects, New Map (the rows below name the macOS and Windows checks).
- **ui**: `END Editor --ui-check` in the gui-sandbox VM: only real input (posted mouse and key events on
  the views, clicks and Accessibility presses on the real controls, menu items chosen the way AppKit
  does after a click); the step it checks is quoted.

| Feature | How the user does it | Covered by |
|---|---|---|
| **Game data** | | |
| Open the Zero Hour folder, find the base game folder | launch (last folder), Game Folders > Zero Hour Folder… / Base Generals Folder… | core (game folder scan, loose files win, archives), ui ("Game Folders > … opened a folder panel"); the folder picked in the system panel: not driven (the panel runs out of process) |
| Status line (objects, INI files, archives, warnings) | toolbar | core ("EditorCore writes the store a client reads"); display only |
| **Objects mode** | | |
| Switch Objects / Maps | toolbar segments | ui ("the toolbar's Objects segment is clicked"; Maps is the launch setting, Open Map File… switches back) |
| Filter by side | sidebar rows | ui ("the side … is clicked", "the table shows its … objects"), core (sides from INI) |
| Search name / model / KindOf | table search field | ui ("the object table's search field", "the search left … rows") |
| Sort by a column | column headers | ui ("the Side column's header sorted the table") |
| Object details (definition, side, model, KindOf, source) | select a row | core (ini_objects_tests: blocks, reskins, child objects), ui ("the details show its model and source") |
| Model preview: meshes, textures, bones, house color, hidden parts, environment-map passes skipped | select a row | core (model_tests: W3D, shaders and passes, textures, skeleton), ui ("the preview shows its model"); how it looks: `--snapshot` (not compared automatically) |
| Animation | pop-up | core ("EditorCore model commands"), ui ("the animation pop-up chose …", "the preview plays it") |
| Play / pause | button | ui ("play/pause is clicked", "it paused or played") |
| Hidden parts | checkbox | core (what the Draw module hides), ui ("Hidden parts is clicked") |
| Orbit and zoom the preview | drag, scroll | ui ("a drag on the preview turns the model", "scrolling zooms the preview") |
| Export GIF (square, wide) | menu > save panel | ui ("Export GIF > Square 800×800 opened the save panel for <suggested name>"); the file chosen in the panel: not driven (out of process); the GIF itself: `END Editor --gif` (same code, run by hand, not compared automatically) |
| **Maps mode** | | |
| Open a big map or a model without stopping the UI: progress, another one chosen meanwhile wins | click a map or an object, then another | core ("A map opens a slice per update: progress, a newer map.open drops it, the preview goes first"), ui ("it loads with its progress shown", "↓ in the list chose the next map … while it still loaded", "the next map … is shown at the end, … never was (its load was dropped)", "the main thread kept running while they loaded", "the preview says it loads …", "the preview ends showing …, not … on the way", "the main thread kept running while the models loaded") |
| Map list (archives, loose Maps folders, user Maps folder), search, open | sidebar | core ("EditorCore lists and opens maps", user maps listed), maps (all 150 open), ui ("the map … is clicked in the map list", the saved map opened from the list) |
| Open Map File… | Game Folders menu | ui ("Game Folders > Open Map File… opened a .map file panel", "switched to the Maps mode"); the file chosen: not driven (out of process); opening any .map path: core |
| Map view: terrain, blends, water, objects with models, markers, links | open a map | core ("Map scene: terrain, water, objects", map_tests), maps (all 150 without warnings); how it looks: `--map-snapshot` (not compared automatically) |
| Map view: an object made of several models (Draw modules with END's `Offset`, e.g. the tech shipyard of `scripts/qa/maps/shipyard/map.ini`) drawn as the game draws it | open a map whose map.ini has one | core ("Draw modules with an Offset are pieces of the object's look"); how it looks: `--map-snapshot` of the shipyard test map (gui-sandbox, END-SHIPYARD-DESIGN.md 10.7); the game: `scripts/qa/maps/run-shipyard-tests-macos.sh` (the map made with agent commands, the shipyard and its ships played headless, `-testMapListObjects`) |
| Models / Markers / Water | checkboxes | ui ("the map.showModels checkbox turns it off and on", markers, water) |
| Pan, orbit, zoom | drag on empty ground, ⌥-drag; trackpad two-finger swipe pans, ⌘ + swipe, a mouse wheel or pinch zooms | ui ("a drag on empty ground pans the camera", "⌥-drag turns it", "a two-finger swipe pans … and does not zoom" (a CGEvent in pixel units, continuous: precise deltas), "a mouse wheel zooms … and does not pan" (line units), "⌘ with a two-finger swipe zooms"); pinch and the rotate gesture: not driven (there is no public API to make magnify/rotate events; they call the same camera functions, zoom and orbit) |
| Select, add to selection, rubber band, clear | click, ⇧-click, ⇧-drag, click on empty ground | core (Flow: clicks, shift clicks and a rubber band), ui ("⇧-click selected both", "the ⇧-drag band selected the duplicates", "a click on empty ground cleared the selection") |
| Select all | ⌘A | core, ui ("⌘A selected all … objects") |
| Place an object, the picker | right click or ⌃-click; the bar's object button | core (Flow: a right click with no object chosen asks for one), ui ("the picker's row … is clicked", "⌃-click placed a second one", "the bar's object button is clicked", "Esc closed it") |
| Start positions as owners (teamStart<N>) | bar and inspector pop-ups | core (Map players: a multiplayer map's start positions…, Flow: a multiplayer map's start positions own objects…), maps (--edit-maps: one object owned by teamStart1 per multiplayer map), game (Catch2 StartPositionOwner; -headless start_owned_* counts), ui ("the Owner pop-up lists the start positions", "the inspector's Owner pop-up chose Start 1", "it is Start 1's") |
| Start labels and colors: "Start N" over each start waypoint, start N's color on its label, waypoint and objects; the inspector's Start position | open a multiplayer map; Markers checkbox; click a start waypoint | core (Start positions: waypoint and team names, and one color each; Flow: a multiplayer map's start positions own objects… (colors); Flow: a start waypoint renamed or moved…), ui ("the map's start waypoints … named Player_N_Start", "each start position has its own color", "the map framed / after a pan / a turn / a zoom: … start labels, each at its waypoint's projected point", "each label is drawn in its start's color", "… behind the camera: … none for the waypoint behind the camera", "Markers off: no start labels …, their pixels gone", "a click on Player_1_Start: the inspector shows \"Start 1\"", "Start 1's object is drawn in Start 1's color") |
| Objects for one side (objectForSide) and the side filter | inspector's For side pop-up; the Side pop-up under the map | core (MapDocument [objectForSide], MapEditor::State [showsObjectFor], Flow: objects for a side (objectForSide) and the view's side filter (view.side), the commands, the agent JSON), game (Catch2 StartPositionSideRule; `scripts/qa/maps/run-object-for-side-test-macos.sh`: an editor-made map with three variants of a base, each side gets only its own) |
| Slot rules | Map Properties' Slots section | core (SlotRulesCommandParser, SlotRulesEditor, SlotStartPositionCheck, SlotRulesCheck; Map slot rules: one undo step per edit, refused by Save…; saved into the .endmap, opened again…; the agent JSON, router and a loopback round trip of `GET /map/slots`) |
| Placement owner | bar pop-up | core (Map players, placement.owner), ui ("the placement bar's Owner pop-up chose …", "owned by the chosen team") |
| Placement angle | bar stepper | core, ui ("the bar's angle stepper is clicked up", "and down again") |
| Move the selection | drag a selected object | core (Flow: a drag on the selection moves it), maps, ui ("the drag moved both by the same offset", "on the ground there") |
| Turn the selection | `[` `]` (15°), `{` `}` (1°) | core, ui ("] turned the selection by 15°", "} turned it by 1° more", "{ and [ turned it back") |
| Delete | Delete key, inspector's Delete | core, maps, ui ("Delete removed the selection", "the inspector's Delete removed the clicked object") |
| Copy, paste at the cursor, duplicate | ⌘C, ⌘V, ⌘D | core (Flow: Delete, turn, copy, paste and duplicate), maps, ui ("⌘C copied 2 objects", "⌘V pasted …, around the cursor", "⌘D duplicated them") |
| Undo, redo of the map's objects (one history with placed objects: copy, fields, tint, damage, ability, slots, build button, Edit for This Map, delete, revert) | ⌘Z / Ctrl+Z, Edit > Undo / Redo, the bar's buttons, This map's Undo / Redo | core (Undo and redo: map object edits and placed objects in one history, the exact text: each step, a typed field one step, no step for no change or a refusal, saved/undone/saved byte for byte, a hand-written CRLF map.ini back byte for byte), Windows ui ("This map's Undo is clicked", "Edit > Redo is chosen"), Windows ui-mapobj ("…: one undo step" per field, "Edit > Undo undid the build button", "This map's Undo undid Edit for This Map", "Ctrl+Z on the map view undid it", "all N steps undone…", "and all redone: as saved"), ui-mapobj (macOS: "This map's Undo is clicked", "Edit > Undo is chosen: the placement is undone"; not run in this round) |
| Undo, redo | ⌘Z, Edit > Redo, the bar's buttons | core, maps, ui ("⌘Z brought it back", "Edit > Redo put it back", "the bar's Undo is clicked", "the bar's Redo is clicked"); ⇧⌘Z typed: not driven (posted key events with ⇧ do not match menu key equivalents; Edit > Redo is the same item) |
| Inspector: angle field and stepper, height, owner, name, script, health, flags | inspector | core (Flow: the inspector edits owner, height and properties), maps (raised, properties), ui ("angle typed", "the inspector's angle stepper", "height typed", "the inspector's Owner pop-up chose …", "name typed", "script typed", "health typed", "the Indestructible checkbox is clicked") |
| Inspector: properties — edit, add (type pop-up), remove | inspector | core, ui ("a new property's key typed", "its type chosen in the pop-up", "Add is clicked", "its value field is typed into", "its remove button is clicked") |
| Waypoint tool: paths, link two | Waypoint button, right clicks, Link Waypoints | core (Flow: waypoints are placed as linked paths), maps, ui ("three right clicks placed three waypoints", "linked into a path", "the inspector's Link Waypoints is clicked") |
| Road and bridge tools, road type, Esc | Road / Bridge buttons, pop-up, two right clicks | core (Flow: roads and bridges are segments), maps, ui ("the Road button chose the road tool", "the road type pop-up chose …", "the Bridge button chose the bridge tool", "Esc cancelled a started road", "the second right click placed the road segment") |
| Notes (what to do, what was refused) | the bar | core (Flow: notes last until the next note or map change), ui (the picker's note) |
| Save Map As (name, Save, Cancel, Replace): always `<name>/<name>.endmap` | ⇧⌘S / File > Save Map As… / the bar's Save As… | core (Flow: Save Map As a name …; Save Map As writes the map's preview into the END map), maps (byte for byte, edits read back), ui ("File > Save Map As… is chosen", "its Cancel is clicked", "saved as ….endmap", "with its 128×128 preview inside", "the .endmap holds the edited map …, nothing next to it", "the sheet asks before it replaces …", "Replace saved over it"), Windows ui ("with its 128×128 preview inside, the EA map chunks inside, nothing next to it"); ⇧⌘S typed: not driven (see ⇧⌘Z) |
| Save writes only END maps (`.endmap`: one file; opened again into the same map, saved again byte for byte; a damaged one refused; `map.save` of a `.map` refused; an opened `.endmap` saved over by Save, an EA map saved as `<name>.endmap`) | `map.save`, `map.save_as`, Save (⌘S, Ctrl+S), ui ("⌘S on the EA map opened the Save Map As sheet", "File > Save Map is in the menu", "⌘S saved over ….endmap, no sheet"), the save panels (`.endmap` only), open panel | core (Commands: the game, models and maps; Flow: Save Map As writes one END map file …; EditorCore edits and saves the open map; Triggers: saved as an END map …; EndMap: written canonically …, hostile files refused, the converter's fixed digests), maps (`--roundtrip-maps` 150 of 150 on the `.endmap`'s chunks); the panels' `.endmap` type: not driven (out of process) |
| Save to another location | the sheet's Other Location… | ui ("Save As > Other Location… opened the save panel in the Maps folder"); the file chosen: not driven (out of process); saving to any path, never into the game folders: core |
| A saved map in the game | the game's map lists | game (every map loads and runs in the game, see Play) |
| **Polygon triggers** | | |
| The layer: outlines and names, areas filled, water and rivers marked, purple, the selected one with handles | the "Polygon triggers" checkbox | core (Polygon triggers: in the store with their kind, points and help), ui-polygons ("the \"Polygon triggers\" checkbox is clicked", "the map draws a name label for each of the N in view", "the checkbox is clicked off: … only the selected one's label is left"), Windows ui-polygons (same); how it looks: screenshots |
| Drawn while the Polygon Trigger tool is current, the checkbox untouched; another tool: drawn only with the layer on | the placement bar's tools | core (… drawn with the polygon tool, picked, dragged and deleted on the map: `polygons_visible`), ui-polygons ("the store says drawn, the layer still off", "the checkbox stays off", "the map draws no polygon trigger", "with the layer on they are drawn with the Waypoint tool too"), Windows ui-polygons (same) |
| The list: search, select, Frame; the selected one's name, kind, flags, layer, id, points; the "?" of each term | the inspector column | core (help of every term), ui-polygons ("the list … is shown with the count", "its row is clicked", "the store selected polygon trigger", "its kind is shown", "Frame is clicked: the camera looks at it", "the \"?\" … its popover shows the core's help"), Windows ui-polygons |
| Draw a new one: right clicks, the first point closes it, Esc, Delete takes the last point | the Polygon Trigger tool | core (Polygon triggers: drawn with the polygon tool…), ui-polygons ("four right clicks: four points drawn", "a right click on the first point made \"Area N\" with 4 points", "it is new, so purple, and selected", "its points are on the ground"), Windows ui-polygons |
| Move a point, insert a point on an edge, move it all, delete a point or it | drag on the selected one; Delete | core (… picked, dragged and deleted on the map; create, edit, rename and delete, one undo step each, refusals make none), ui-polygons ("the press took its point 2", "its point 2 is where the mouse let go", "one undo step", "its Delete button is clicked"), Windows ui-polygons |
| Rename (unique among polygon triggers and waypoints), refusals | the name field | core (refusals: fewer than 3 points, a name in use, a waypoint's name, empty, no such id or point), ui-polygons ("\"Strait\" is typed into its name field: the store renamed it, one undo step"), Windows ui-polygons |
| Undo, redo | ⌘Z / Ctrl+Z, Edit > Redo | core (every step undone back to the map as read, redone), ui-polygons ("⌘Z put point 2 back", "Edit > Redo is chosen: it moved again", "⌘Z brought Strait back, selected"), Windows ui-polygons |
| Saved in the `.endmap` (its chunks), opened again; an untouched map byte for byte | Save, Save Map As | core (saved into the END map's chunks, opened again the same; every edit undone: the untouched bytes), maps (`--roundtrip-maps` 150 of 150; `--edit-maps` draws, moves a point of and renames one on every map: 150 of 150) |
| Agent server: `GET /map/polygons`, `/map/polygons/<id>`, the `polygon.*` commands | curl | core (requests read, the router against fakes, the JSON shapes), game script (`run-editor-area-test-macos.sh`: Strait and Kharg from coordinates, a refused duplicate name) |
| The game links an area made in the editor | Play / `-testMap` | game (`run-editor-area-test-macos.sh`: DeathsInStrait = 1, DeathsInKharg = 0; the checker's error for an unknown area) |
| **Terrain model (T0)** | | |
| The terrain read into the model and written back (HeightMapData 4, BlendTileData 8), every chunk field kept | open a map, save after a terrain change | core (Terrain: the test map's chunks…, out-of-range indices…, tables of no records…), maps (`--reencode-terrain`: 116 of 116 byte for byte, 34 older ones read back the same; `--roundtrip-maps`) |
| Passability bits kept; the engine's rule from heights; older versions read like the engine | — | core (Terrain: the passability bits and the engine's rule…, older BlendTileData versions…) |
| Terrain edits in the undo history; save writes the chunks only after one | no tool yet (core API) | core (Terrain edits are undo steps…, … the 32 x 32 blocks…) |
| Agent server: `GET /map/terrain`, `GET /map/terrain/at` | curl | core (requests read, the router against a fake, the store reader), curl against `end-editor-cli --serve` |
| **Water (T4)** | | |
| Water area: right clicks (the first point closes it), every point at the tool's height; `water.area` from a polygon or rect, made or replaced by name | the Water tool (Area), curl | core (Water: water.area… write the water flag and the height on every point; the water tool draws, fills and picks water areas), ui-water ("a right click on the first point made \"Water Area N\", a water area with 4 points", "every point is at the height"), Windows ui-water (same) |
| Water fill: traced where the water meets the ground (WorldBuilder's fill) | the Water tool (Fill), `water.fill` | core (Water fill: WorldBuilder's trace around a fixture basin; … reaches the map's edge; the flow test's fill), ui-water ("a right click traced \"Water Area N\"", "every point at"), Windows ui-water |
| A water area's height on every point, undo | the Height field, `water.height` | core (water.height, every step undone to the untouched bytes), ui-water ("29 is typed into its Height field", "⌘Z put it back"), Windows ui-water |
| Every tool and Undo, Redo, Save As shown whole at any window width (the actions wrap under the tools, the tools into rows) | the placement bar | ui-water ("the smallest window (1000 wide): the tool Water is shown whole", "placement.saveAs is shown whole", "the map column … is inside the window"), Windows ui-water ("a window 1000 wide: placement.tool.water is shown whole") |
| The tool draws and picks water areas only, the layer untouched; leaving it drops them; its hint goes | the placement bar | core (the water tool…; Tools: picking another tool clears the hint), ui-water ("its water areas drawn, the layer off", "a click in the middle selected a water area", "the map draws no outline"), Windows ui-water ("the water tool's hint is gone") |
| "?" of the Water tool, fill, height | the placement bar, the Height field | core (help of every term), ui-water ("its popover shows the core's help"), Windows ui-water |
| The tool's options on a row of their own: the height field keeps its width (fits "159.375") on a maximized and on the smallest window, in Area and Fill | the placement bar | Windows ui-water ("the tool's height field is shown N wide, \"159.375\" needs M") |
| Agent read side: the water at a point, `GET /map/snapshot?layers=water` | curl | core (the agent's read side…; requests read; the router against a fake), game script (the editor's answer at the two points) |
| The game: a water area is `CELL_WATER`, a GROUND locomotor may not enter, a WATER one may | Play / `-testMap -testMapCells` | game (`run-editor-water-test-macos.sh`: type=water ground_locomotor=no water_locomotor=yes in the sea, the reverse outside) |
| **New map (T1)** | | |
| New Map: name, size (presets that fit the 16 MB transfer limit), border, base height, texture, start positions; each "?" | File > New Map… (⌘N / Ctrl+N), `map.new`, `GET /new_map`, `GET /terrain/textures` | core (New map: the commands…, the sizes…, Flow: map.new writes the new map…), ui-newmap ("the sheet shows WorldBuilder's defaults", "the \"?\" of size is clicked", "its popover shows the core's help", "120 is typed into the width", "a second texture … is chosen", "4 start positions are chosen"), Windows ui-newmap (same) |
| The new map: every chunk of 1.9 (WorldBuilder's order and versions), GameData's lighting and weather, the skirmish sides, the Default Water, start waypoints 1..N, saved as `<name>/<name>.endmap`, opened, listed as "Name (N)" | Create | core (New map: every chunk of a new multiplayer map, read back with no warnings; Flow: map.new…), maps (`--new-map-sizes`), ui-newmap ("the new map is made and opened", "saved in the game's Maps folder", "160 × 140 samples at 12.5", "the window switched to the Maps mode", "four start waypoints", "the skirmish sides", "the Default Water", "four start labels"), Windows ui-newmap, game script (`run-editor-new-map-test-macos.sh`) |
| A name in use: Replace | the sheet, `map.new … replace` | core (error:map_exists, replace), ui-newmap ("the sheet asks before it replaces … (Replace)", "Cancel made nothing"), Windows ui-newmap |
| Start positions moved, placed, counted, one undo step each | drag a start waypoint, `map.start`, `map.starts` | core (Flow: start positions are moved, added and removed…), ui-newmap ("the drag moved start 1 …, one undo step", "⌘Z put it back"), Windows ui-newmap, game script (`map.start`) |
| The map-level check: Save and Play with fewer than two start positions warn | Save, Play | core (the warning on Save, kind warning; map_edit_tests, map_flow_tests) |
| The game plays a new map as a skirmish with AI opponents | Play / `-testMap` | game (`run-editor-new-map-test-macos.sh`: TEST_MAP ok mode=skirmish positions=4, the AI owning objects, the logic CRC) |
| **Heights (T2)** | | |
| Raise, Lower, Plateau, Smooth with a round or square brush, width, feather, strength; a stroke is one undo step | the Heights tool, press and drag | core (Height brush: WorldBuilder's falloff…; Raise and lower: a fixture stroke's exact heights…; stop at 0 and 255; Plateau…; Smooth…; A stroke is one undo step…; Heights: a stroke with the mouse…), ui-heights ("the ground under the press rose", "one undo step for the whole stroke", "⌘Z put the ground back", "the plateau pulled the ground under the press to"), Windows ui-heights |
| Ramp between two points | the Ramp tool's drag, `terrain.ramp` | core (Ramp: a straight slope…), ui-heights ("the release made the ramp, one step"), Windows ui-heights, game script |
| The passability bits by the engine's rule on every sample set | every height edit | core (… the passability by the rule; checkBitsByRule after every tool), game script (the wall's side is `type=cliff`, its top and the ramp clear) |
| Shape commands: `terrain.height` (set, raise, lower, at_least, at_most; disc, rect, polygon, path; feather), `terrain.smooth`, `terrain.heights` | curl | core (Height commands: read once…; Shape commands…; Heights: … a shape command), game script |
| The view's chunks and the objects follow every height edit, undo and redo | — | core (Heights: … the view's chunk, the tree), ui-heights ("the view took the chunks built again", "the objects are back on the ground"), `--perf` (brush) |
| Settings and "?" of the height tools | the placement bar | core (the settings in the store), ui-heights ("the store's tool is raise; the brush…", "its popover shows the core's help", "60 is typed into the brush's width"), Windows ui-heights |
| `GET /map/snapshot` heights and passability layers | curl | core (requests read; the router against a fake; Heights: … the agent reads the heights and the passability), game script |
| A terrain stroke and its undo on every map give the original bytes | `--edit-maps` | maps (`-- terrain: N of 150`) |
| **Textures (T3)** | | |
| Paint with a round or square brush; the edges blended at the release; a stroke is one undo step | the Textures tool, Paint, press and drag | core (Blend shapes…; autoBlendOut…; 3-way blends…; Paint: a command and a stroke…), ui-textures, Windows ui-textures |
| Fill (and replace), Eyedropper, Blend (Auto Edge Out) | the Textures tool's modes, `terrain.fill`, `terrain.blend` | core (Fill: WorldBuilder's flood fill…; Paint: … the eyedropper, fill), ui-textures, Windows ui-textures, game script |
| `terrain.paint` shapes (disc, rect, polygon, path), `auto`/`none` | curl | core (Texture commands: read once…; Paint: a command…), game script |
| The engine's limits refused (tiles, classes, terrain texture space, blend tiles after optimizing) | any texture edit | core (Texture limits…) |
| Optimize on save; the look kept; the map read back the same | map.save after a texture edit | core (optimizeTiles…), game script ("saved (optimized) and opened again") |
| A painted map plays in the game, the same logic CRC on macOS and Linux | — | game script (`TEST_MAP ok`, `logic_crc`) |
| The palette: classes under their Class, swatches, "?" of each type and term | the Textures tool | ui-textures, Windows ui-textures |
| The palette's line "Terrain texture: N% used" (bar, "?"), textures that don't fit greyed with the reason; `GET /terrain/textures` `usage`, `fits` | the palette | core (Texture usage: the fit check's own numbers…; the router's /terrain/textures), ui-textures ("the palette's line reads…", "the terrain texture's share grew…", "…is back"), Windows ui-textures (same) |
| The atlas made again when the map's classes change, and after undo | first use of a texture | core (stroke flow), ui-textures ("atlas_revision grew…"), Windows ui-textures |
| `GET /map/snapshot` textures layer, `GET /map/terrain/at` blends, `GET /terrain/textures` swatches | curl | core (router, JSON shapes), game script |
| A paint stroke and its undo on every map give the original bytes | `--edit-maps` | maps (`-- paint: N of 150`) |
| **Passability and cliff textures (T5)** | | |
| The Passability brush (passable, impassable), a stroke is one undo step | the Textures tool, Passability, press and drag | core (The Passability brush: a stroke is one undo step…), ui-passability, Windows ui-passability, game script |
| `terrain.passability` shapes with `auto`, `passable`, `impassable`; the bits in BlendTileData version 8's rows | curl | core (Passability commands: read once…; terrain.passability: the bits written in version 8's rows…), game script |
| The overlay of the stored bits: shown with the brush, the view's switch | the view's Passability switch, `terrain.passability_overlay` | core (… the overlay shown while it is the tool; the overlay's triangles), ui-passability, Windows ui-passability |
| A painted wall is a cliff for the game's pathfinder, both its sides clear; a passable gap on steep ground clear; the same logic CRC on macOS, Linux and Windows | — | game script (`TEST_MAP cell … type=cliff` / `type=clear`, `logic_crc`) |
| Cliff texture (doCliffAdjustment): stretched coordinates, neighbours joined, flat cells matched; one undo step | the Textures tool, Cliff texture, `terrain.cliff_texture` | core (Cliff texture: WorldBuilder's doCliffAdjustment on a fixture wall; … one undo step), ui-passability, Windows ui-passability, game script |
| A single painted tile and every blend join stretched cliff cells (updateFlatCellForAdjacentCliffs) | Paint with a brush 1 wide | core (Cliff texture: a single painted tile joins…) |
| `GET /map/terrain/at` cliff_texture_class, the snapshot's painted_cells, the passability settings in `GET /state` | curl | core (router, JSON shapes), game script |
| A Passability stroke and its undo on every map give the original bytes | `--edit-maps` | maps (`-- passability: N of 150`) |
| **Agent server** | | |
| Drive the running editor over HTTP: commands, answers when their work is done (a map opened over several updates), state and store reads, refusals, browsers refused | `END_EDITOR_AGENT=1`, `curl` (see "Agent server") | core ("Agent requests are read once into typed values", "Agent JSON: ..." (each answer model's exact shape and its round trip), "Agent router: ..." (every request against fakes of the editor and the readers: statuses, a command's answer once its work is done, 409, 202, an exception is a 500), "Agent server: real requests over loopback, answered by updates only, async across them", "Agent server: END_EDITOR_AGENT starts it through the C ABI"); the macOS app in the gui-sandbox VM driven with curl (game.open, map.open, map.place, selection.set; the map shown with the selected objects): by hand, not automated |
| **Map objects (map.ini, map.str)** | | |
| The map's own objects in the Objects mode: "This map" in the sidebar, the Map column (Map copy / Map edit / Map), names in game from the string table | open a map, Objects mode | core (Flow: a hero copied for one map…: objects rows, layer), ui-mapobj ("the table marks it \"Map copy\""), Windows ui |
| Copy to This Map… (a new object), Edit for This Map (an override) | the buttons under "This map" | core (Flow: a hero copied…; Flow: delete a copy, revert…), ui-mapobj ("Copy to This Map… is clicked", "the copy's name is typed", "Edit for This Map is clicked"), Windows ui (copy) |
| Name in game, scale, color tint, cost, build time, health, armor | the copy's fields | core (Flow: a hero copied… — the map.ini lines), ui-mapobj (name, scale, tint G and B, cost typed, each "is in the store"); build time, health, armor: core only |
| Weapon damage (the map's copy of the weapon) | the Damage fields | core, ui-mapobj ("primary damage 250", "secondary damage 500") |
| Command set: an ability of another object (its weapon in a free slot, the button for that slot; special power modules) | a slot → Ability from Another Object… | core (Command_TestSnipe_TERTIARY, AutoChooseSources), ui-mapobj ("slot 3 of the copy's own command set is Command_GLAInfantryJarmenKellSnipeVehicleAttack_TERTIARY", "the copy got the sniper rifle as its TERTIARY weapon"); special power modules: core only by code path, not tested with game data |
| A building builds the unit (its build button made from the original's) | the building's slot → Build Unit… | core, ui-mapobj ("slot 5 of AmericaBarracksCommandSet builds the copy"), game (`built_by=AmericaBarracks:5`) |
| The command set's +: Build Unit…, Ability from Another Object…, Command Button… into the next free slot; refused when it has it already or is full | + Add Button under the slot grid | core (The command set's +: …, a full set refused, no undo step), Windows ui-mapobj ("+ Add Button is clicked: its menu opens", "Build Unit… opened the picker", "the next free slot (5) … builds the copy", "+ Build Unit with the copy again is refused …", "Command Button… opened the button picker", "… is in the next free slot (9)") |
| Purple: the map's objects in the table, changed fields, weapons and slots | open a map, Objects mode | core (… what the map changes (purple): map_changed, changed_slots, back to not purple), Windows ui-mapobj ("the copy's changed fields are the map's (purple)", "slot 5 is the map's (purple), slot 3 the game's"), ui-mapobj (macOS: same two, not run in this round); the colors: screenshots |
| Game values, read-only, with or without a map (fields, weapons, command set) | select any object | Windows ui-mapobj ("its game values and command set are shown without a map: slot 1 the dozer, slot 9 the radar upgrade" for ChinaCommandCenter, "its game values are shown read-only …"), ui-mapobj (macOS: "its game values are shown read-only …", not run in this round) |
| Move left/right, empty a slot | a slot's actions | core (swap, empty: the object gets a set of its own); not driven in the UI checks |
| Delete from Map, Revert to Game (and what was made for them) | the buttons | core (Flow: delete a copy, revert a game object, refusals); Windows ui (Delete from Map) |
| map.ini and map.str written inside the END map (and the test copy), byte for byte when unchanged; an EA map's own map.ini read and kept | Save, Save Map As, Play | core (saved, opened again; a broken map.ini saved unchanged), maps (`--roundtrip-map-ini`: 93 of 93), ui-mapobj ("map.ini has …" read from the saved `.endmap`, "the reskin comes before the Object blocks", "the test copy is an END map file with the map.ini") |
| The map's own animation clips (17/12/2026): `art/w3d/<clip>.w3d` next to an EA map read when it is opened and written into the `.endmap`, an opened `.endmap`'s clips kept when it is saved again; a map.ini's `ExtendModule` block read without notes; such a map is written as END map format version 2 (`FormatVersionRule`), a map without them stays version 1. No view or editing of the clips yet (an animation editor would need: a list of the map's clips, import of a `.w3d` with its name check, a preview on the unit's skeleton, and the `ExtendModule` states that use each clip) | put the files in the map's folder; Save, Save Map As | core (Map animation clips: kept from the map's folder into the END map, and through open and save again; the names map_files takes, only W3D animations named as their file accepted, an END map file carries them, the editor reads the art/w3d folder), game (`scripts/qa/maps/run-map-animation-tests-macos.sh`: `end-editor-cli --end-map` packs a map's clip, the game plays it and the next map does not see it) |
| Validation notes | under each object, the map.ini disclosure | core (Notes: what the game would refuse in a map.ini) |
| Scale and tint drawn (preview over a 10-unit grid; the map view) | select / place a map object | ui-mapobj ("the preview draws it scaled and tinted", "a right click placed the copy, drawn at scale 2 …"), Windows ui-mapobj ("the map view draws it at scale 2 with tint <1, 0.3, 0.3>", "without the tint the copy is drawn in its own colors (… pixels differ)", "the map view draws it tinted again"); macOS pixels: screenshots, not compared |
| The game reads it | Play | game (`-headless -testMap … -testMapObject`: template, cost, scale, tint, placed, built_by) |
| **Map properties and strings** | | |
| The map's name: WorldInfo's mapName, the name the map list shows and where it comes from | Map > Map Properties…, the name field, Set / Remove | core (Map properties: mapName and the map list's name, map.str entries…; saved into the .endmap…), maps (`--edit-maps` gives every map a mapName and its string, read back: 150 of 150), ui-mapprops ("WorldInfo's mapName is MAP:UICheckName, purple, one undo step", "the list shows MISSING…", "the list shows UI check map…", "no mapName: the list shows the file name…"), Windows ui-mapprops |
| map.str entries: add, change, delete, one undo step each, what uses each, the game's own label warned | the strings list, Add / Change, Delete, a row click | core (the commands, refusals, undo and redo, the .endmap's rows), ui-mapprops ("map.str has two entries…", "the row's label and text are in the fields", "the delete is undone (one step)", "redone"), Windows ui-mapprops |
| The "?" of WorldInfo, mapName, the list's name, map.str | the "?" marks | core (editor_terms), ui-mapprops ("it says mapName is a label the map list looks up"), Windows ui-mapprops |
| Saved in the `.endmap`, opened again | Save | core (the WorldInfo chunk written again, the others as they were; undone back to byte for byte), ui-mapprops ("opened again: mapName MAP:UICheckName…"), Windows ui-mapprops |
| Button image and portrait drawn from the object's models (`mapobj.cameo`; `GET /map/cameos`, `/map/cameos/<image>`; `--render-cameo`) | curl, CLI | core (Flow: an object's button image and portrait drawn from its models; the cameo renderer, its cache, the ModelCameo reader, base64: cameo_tests.cpp; the router's answers), game (`scripts/qa/maps/run-shipyard-tests-macos.sh`: the shipyard's and ships' pictures drawn, cached, read back) |
| Agent server: `/map/properties`, `/map/strings`, `map.world_info.*`, `map.str.*` | curl | core (the requests are read, the router's answers, the store readers), curl against `end-editor-cli --serve` (the playtest map rebuilt) |
| Agent server: `map.ini.set` (the whole map.ini), its object placed at once | curl | core ("Scripts import and map.ini.set through the C ABI…"), curl against `end-editor-cli --serve` (a map.new map with the shipyard's map.ini) |
| Agent server: `scripts.import` of a .scb (scripts, groups, teams; refusals; one undo step) | curl | core ("Scripts import: …" on made-up maps and files: order, teams, names added to the table of contents, refusals, undo to the exact bytes; through the C ABI: the store's rows), curl against `end-editor-cli --serve` (the computer players' ship teams into a map.new map, saved, opened again) |
| **Triggers** | | |
| Map \| Triggers \| Legacy scripts | Maps mode switch | ui-triggers ("the segments are Map, Triggers, Legacy scripts"), Windows ui-triggers |
| Categories and triggers: add, rename, move, delete, flags, comment | New Category…, New Trigger…, the name field, the category pop-up, Enabled / Initially on | core (Triggers: a whole set built with the commands…), ui-triggers ("the category name is typed", "the trigger is in the category Oil, purple"), Windows ui-triggers |
| Lines from the function list; set, if | the + of a section, the function list, Set Variable, If / Then / Else | core, ui-triggers ("the event reads \"Every 5 seconds of game time\"", "the action is set Tension = 0", "the if is the second action"), Windows ui-triggers |
| An argument, a nested one | click it; Function / Value / Preset / Variable / Arithmetic / Text | core (the parts with their paths, a nested argument set deeper), ui-triggers ("the action is set Tension = min(0, 1000)"), Windows ui-triggers |
| Drag a line | the line's handle onto another row | core (moves within and between lists, refusals), ui-triggers ("the set line is in the if's Then"), Windows ui-triggers (the real mouse) |
| Turn a line off and on, delete, edit as text | the line's context menu | core (a line turned off is a comment; an if refused) |
| Text view: Apply, errors at line and column | Lines \| Text, Apply | core (map_trigger_apply, checker errors with their line), ui-triggers ("the trigger's text is applied", "the broken text is refused at line 3", "the text view lists the error"), Windows ui-triggers |
| Section icons: 🚩 Events, ❓ Conditions, ⚡ Actions (as Warcraft III's editor); in color on Windows too (Direct2D color glyphs, WPF has none) | the Lines view's headers | by eye (screenshots in light and dark); one place to change them: `TriggerSectionIcon` (macOS `macos/TriggerSyntax.swift`, Windows `Views/TriggerSectionIcon.cs`) |
| Text view in color: keywords, types, events, conditions and functions, actions, predefined variables, variables, texts, numbers, comments, operators, errors (a stray character, an unclosed text, a bad escape, an unknown function: red, underlined); Xcode's colors on macOS, Visual Studio's on Windows, light and dark | Lines \| Text | core (`end_triggers_highlight_tests.cpp`: every kind, half-typed texts, the three units of a place, a line alone, the C ABI); by eye (screenshots) |
| Variables; predefined start values, purple | Variables… | core (purple on and off, a key the game does not have), ui-triggers ("… starts at 777 on this map: purple", "back to the game's value: not purple, nothing stored"), Windows ui-triggers |
| One undo step per edit | Edit > Undo / Redo | core, ui-triggers ("every edit was one undo step", "Undo brings the text back", "Redo applies it again"), Windows ui-triggers |
| The run order: one list for the map, across categories; a new trigger runs last; Earlier / Later; the whole set as text in its written order | the tree's numbers, Run order with Earlier / Later and its "?" | core (Triggers: the run order is one list for the map…), ui-triggers ("Calm (Tension) runs last…", "Calm runs first now, past the other category's triggers…", "it says the run order is one list for the map…", "undo put Calm first again (one step)"), Windows ui-triggers; `triggers.set_all_text`: core and curl |
| Saved in the `.endmap`, opened again | Save, open it | core (byte for byte, the rows), ui-triggers ("opened again: the same triggers…"), Windows ui-triggers |
| The last test play's runtime errors: failed trigger marked, the failing line red with the error, the list that selects the line, the text view at line and column | Play (or `play.read_log`), the "Last test play" list | core (Play errors: …; Triggers: the last test play's runtime errors from its play.log…), ui-triggers ("the tree marks the category Oil (closed)…", "its category opens: the tree marks Oil income failed in test play", "the failing line is red with the error", "the text view lists the test play's error at line 7, column 21", "a log without errors clears them"), Windows ui-triggers (same); the game's log end to end (`end-editor-cli --serve`, 02/12/2026, by hand) |
| Object events (`object.did_die`, `object.will_destroy`, `object.did_destroy`) and the engine's KindOf, ObjectStatus, DeathType, the kill scored | the function list, the argument dialog's presets | core (end triggers: the object events and the engine's enumerations; EndTriggers VM: the object events and conditions in the engine's terms), the game (`run-end-trigger-tests-macos.sh`: the barracks did die once and its debris too, will/did destroy after, a KindOf condition leaving only the building, DESTROYED only at did_destroy, the same events after a save and load) |
| The "?" help of the engine terms | hover or click the "?" of a line, of a function in the lists, of the argument dialog | core (Triggers: the "?" help of the engine terms, from the core…; end triggers: the engine's names and the "?" help…), ui-triggers ("the line's \"?\" is clicked", "the popover shows the core's help: dead, the kill counted, still on the map, debris", "it says what KindOf is in the engine"), Windows ui-triggers (same, with the pop-up) |
| The Hormuz set (END-TRIGGERS-DESIGN.md 13, 13.2): areas (polygon triggers) and their test, object types, players, labels, DepositAmount, the income display, the message line, the radar event (`radar.create_event`, `radar_event_type`), the object's player (`object.controlling_player`, `player.is_playable_side`), with their "?" | the function lists, a line, the argument dialog (the RadarEventType names as presets) | core (end triggers: the Hormuz tension set checks clean / round trips, read from `scripts/qa/maps/hormuz/hormuz.etg`; EndTriggers VM: the Hormuz set through the engine: tension, radar events, oil price, income display, crisis (100 minutes against a model of the rules); EndTriggers VM: radar.create_event takes its object and the engine's RadarEventType; EndTriggers VM: min, max, clamp; players linked or called; the income display shown and hidden; end triggers: the object events and the engine's enumerations (the radar event's refusals); end triggers: the engine's names and the "?" help; EndTriggers VM: the object's controlling player and whether it is a playable side; Triggers: the "?" help of the engine terms (25 helped functions, the area, message and radar lines, the RadarEventType presets); the agent server's `/triggers/functions?search=radar`), ui-triggers (step 12: "the condition list has the \"?\" of area.contains", "the action list has the \"?\" of oil.show_income", "it names EA's script action", "it names EA's script action and the engine's Radar::createEvent", "the action is message.all, its help says where EA's DISPLAY_TEXT shows text"), Windows ui-triggers (same), the game (`run-end-trigger-tests-macos.sh`: HormuzTest over 60, 390, 690, 1650, 3330 frames: TensionPoints, TensionLevel, DepositAmount (the initial $100), the income display, player0's money and the radar events as the rules give them, the crisis once; HormuzProbe: debris, hulls, a unit outside the areas, a ToxicInfantry and a FlamingInfantry, a GLA hole and a civilian shop died and added nothing), the replay CI (`macos_1p_hormuz_end_triggers.rep` on the generated map) |
| Agent server: `/map/triggers`, `/map/triggers/<name>`, `/map/triggers.etg`, `/triggers/functions`, the commands | curl | core (the requests are read; "Agent server: real requests over loopback…": the commands, then each endpoint's answer, a name with `%` and `+`, a 404, the search by phrase, `parameters` as a list); `end-editor-cli --serve` on Tournament Desert driven with curl (01/12/2026, by hand) |
| **Scripts (read-only)** | | |
| The map's scripts: players, groups, scripts in WorldBuilder's order, roles, counts, marks | Maps mode, Map \| Scripts | core (Scripts in the store: players, the tree…; Scripts: the PlayerScriptsList is read as the engine reads it), maps (`--all-maps`: every script line of the game's maps has its template), ui-scripts ("the Scripts segment is clicked", "the player … is clicked in the tree", "its group … is clicked") , Windows ui-scripts (same) |
| A script's If (OR blocks of AND-ed conditions), Then, Else as WorldBuilder's sentences, values highlighted | click a script | core (the sentences and their parts), ui-scripts ("each of its N sentences is shown as the store has it", "a sentence's parameter is one of its parts"), Windows ui-scripts (same) |
| Hints (multiplayer, mission, roles, flags, special names) | select the map, a player, a script | core (the hints' topics), ui-scripts ("the map's hints are shown", "its role says what the game keeps", "its hints are shown"), Windows ui-scripts |
| A map without scripts says so; nothing to open (no disclosure arrow on an empty player or group); a player's count ("No scripts") | open a map without scripts (Bitter Winter) | core (a map without scripts says so in plain words), ui-scripts ("it says \"This map has no scripts.\" above the tree", "none of its N players has a disclosure arrow", "its count says \"No scripts\""), Windows ui-scripts ("… can be opened (no expander)") |
| Search over names, comments, sentences | the tree's search field | ui-scripts ("the tree says scripts found: N", "the found script … is clicked"), Windows ui-scripts |
| The templates match the engine | — | core (Script templates: the core's tables are what the engine's source says) |
| **Play** | | |
| Play: save the map with its unsaved edits to the test copy and start the game on it | toolbar Play, ⌘R, Map > Play Map | core (Flow: Play saves the map with its unsaved edits …: the command line, the environment, the user's map left unsaved, the test copy an `.endmap` alone in its folder), ui ("the toolbar's Play is clicked", "the game runs", "with -testMap on the test copy and the settings", "the game started the test copy", "⌘R started the game again", "Map > Play Map started it again") |
| Play again / Stop Game | ⌘R again, Map > Stop Game | core (Flow: Play again closes the game the last Play started), ui ("the first game is closed", "the game ended") |
| Play settings: faction, color, start position, AI opponents, AI difficulty, game app, Default, Choose… | toolbar Play Settings | core (Flow: Play settings: defaults, refused values, kept across sessions; Commands: the Play button's settings), ui ("Faction: FactionChina chosen", "Color: Blue chosen", "Start position: 2 chosen", "the AI stepper's up arrow", "the difficulty's Hard is clicked", "the game app typed", "Default is clicked", "Play settings > Choose… opened an app panel"); the app chosen in that panel: not driven (out of process) |
| The game goes straight into the map (skirmish for maps with start positions, a mission otherwise) | — | game (all maps, untouched and edited: placed units, waypoints, a road), ui (the windowed game in the VM, see below) |

