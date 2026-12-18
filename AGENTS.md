# Instructions for AI coding agents

This file is the source of truth for agents working in this repository. Where the upstream
hints in `.github/instructions/` or `.github/copilot-instructions.md` disagree with it, this
file wins.

## What this project is

A fork of [GeneralsX](https://github.com/fbraz3/GeneralsX) (itself built on TheSuperHackers'
GeneralsGameCode, EA's GPL v3 source release) with the iOS/iPadOS port on top. It has three
parts:

1. **The game, cross-platform.** Command & Conquer Generals: Zero Hour (primary) and the base
   game, from one source tree, on:
   - **Windows**: MSVC x86 (32-bit) build, preset `win32-vcpkg`, native DirectX 8 and Miles.
   - **macOS**: arm64, preset `macos-vulkan` (DXVK → Vulkan → MoltenVK → Metal, SDL3, MiniAudio).
   - **Linux**: x86_64, preset `linux64-deploy` (DXVK, SDL3, MiniAudio), built in Docker.
   - **iOS / iPadOS**: arm64, presets `ios-vulkan` (Zero Hour) and `ios-vulkan-generals`.

   Windows is a first-class target, not an experiment: every platform must simulate the game
   identically, because cross-platform play needs the same logic CRCs everywhere.
2. **The END mod ("Empires Never Die").** Our own build and content of Zero Hour: its own
   network and lobby later, maps, factions, units. The plan and the owner's decisions are in
   `docs/WORKDIR/planning/PLAN-023_MOD_IDEAS_ASSESSMENT.md`. No EA marks in our names; players
   use their own copy of the game data.
3. **The END Editor** (`Editor/`, see `Editor/README.md`), a native map and object editor:
   - `Editor/core/`: headless C++20 library with all editor logic. It reads the game data
     itself (`.big` archives, loose files) and does not link the engine. Core → client: a SQLite
     store (WAL) that only the core writes (`core/src/storage.h`). Client → core: tab separated
     text commands through a C ABI (`core/include/end_editor/editor_core_c.h`), parsed once
     into typed values (`core/src/commands.h`). Work runs in slices in `end_editor_update()`.
   - `Editor/macos/`: SwiftUI client (links the core's static library).
   - `Editor/windows/EndEditor/`: WPF client (.NET 8, Direct3D 11), calls the core's DLL.
   - `Editor/linux/`: gtkmm-4 client (C++, links the core's static library, OpenGL 3.3 in a GtkGLArea). **Never Qt.**
   - Clients decide nothing: they turn input into commands and draw what the store says.

## Directories

- `GeneralsMD/`: Zero Hour. `Generals/`: base game. `Core/`: code shared by both.
- `Core/GameEngineDevice/`, `Core/Libraries/Source/Platform/`: platform code.
- `Editor/`: the END Editor (above).
- `Tests/Catch2/`: our unit tests (own CMake project); `Tests/replays/macos/`: the test replays.
- `scripts/build/{macos,linux,ios}/`, `scripts/qa/replays/`, `scripts/qa/editor/`: build and test scripts.
- `ios/`: XcodeGen signing stub and staged iOS config. `Patches/`: patches for dependencies.
- `docs/WORKLOG/`: monthly diaries. `docs/WORKDIR/`: plans, reports, lessons.
  `docs/HOWTO/`: user guides. `docs/BUILD/`: per-platform build notes. `docs/port/`: iOS port log.
- `references/`: upstream checkouts for study (git submodules); never build from or copy blindly.

## Building the game

Game data is never in the repository. Scripts default to `~/GeneralsX/GeneralsZH` and
`~/GeneralsX/Generals`, or take `CNC_GENERALS_ZH_PATH` / `CNC_GENERALS_PATH`.

macOS:

```bash
./scripts/build/macos/build-macos-zh.sh     # checks deps, configures macos-vulkan, builds z_generals
./scripts/build/macos/deploy-macos-zh.sh    # ~/GeneralsX/GeneralsZH + run.sh
./scripts/build/macos/bundle-macos-zh.sh    # GeneralsXZH.app (what the replay tests run)
# or by hand:
cmake --preset macos-vulkan
cmake --build build/macos-vulkan --target z_generals     # g_generals for the base game
```

On the development Mac, `/Applications/END.app` (the game) and `/Applications/END Editor.app` follow
`fork/dev` by themselves: the LaunchAgent `studio.fnc.end-apps-update` runs
`scripts/tooling/update-end-apps-macos.sh` every 10 minutes (own clone and build dirs in
`~/GeneralsX/var/end-apps-build.noindex/`, low priority, incremental, no swap while the app runs).
Log `~/GeneralsX/var/end-apps-update.log`; stop with `launchctl bootout gui/$(id -u)/studio.fnc.end-apps-update`,
update now with `launchctl kickstart gui/$(id -u)/studio.fnc.end-apps-update`. Details in `scripts/README.md`.

Linux (the build needs the Docker image; the scripts make it):

```bash
./scripts/build/linux/docker-configure-linux.sh linux64-deploy
./scripts/build/linux/docker-build-linux-zh.sh linux64-deploy
```

Windows (Visual Studio 2022, from an x86 developer environment, `VCPKG_ROOT` set):

```bat
call "...\VC\Auxiliary\Build\vcvarsall.bat" x86
cmake --preset win32-vcpkg -DRTS_BUILD_ZEROHOUR=ON -DRTS_BUILD_OPTION_SAGE_PATCH=OFF -DSAGE_USE_DX8=ON
cmake --build build\win32-vcpkg --config Release --target z_generals
```

The exact flags CI uses are in `.github/workflows/replay-tests-crossplatform.yml`.

iOS: see "Quick start — iPhone / iPad" in `README.md` (`fetch-moltenvk.sh`, `stage-fonts.sh`,
`cmake --preset ios-vulkan`, then `scripts/build/ios/package-ios-zh.sh`).

## Building and testing the editor

```bash
cmake -S Editor/core -B build/editor-core -DCMAKE_BUILD_TYPE=Debug
cmake --build build/editor-core
ctest --test-dir build/editor-core --output-on-failure      # core tests, no game data needed

# with real game data:
build/editor-core/end-editor-cli <zh> --base <generals>      # what the store holds
build/editor-core/end-editor-cli <zh> --base <generals> --all-maps
build/editor-core/end-editor-cli <zh> --base <generals> --roundtrip-maps <dir>   # byte for byte
build/editor-core/end-editor-cli <zh> --base <generals> --edit-maps <dir>
build/editor-core/end-editor-cli <zh> --base <generals> --reencode-terrain       # terrain model, byte for byte

Editor/macos/build.sh                                        # build/editor-macos/END Editor.app
./scripts/qa/editor/run-play-smoke-macos.sh [GeneralsXZH.app]   # the game starts every saved map
```

Linux: `cmake -S Editor/linux -B build/editor-linux -G Ninja && cmake --build build/editor-linux && ctest --test-dir
build/editor-linux` (GCC 14+, gtkmm-4; `Editor/linux/Dockerfile` is the Ubuntu 24.04 environment), then
`Editor/linux/run-ui-checks.sh build/editor-linux <zh> <generals> <out dir>` (the UI check and the light and dark
screenshots under Xvfb).

Windows: `powershell -ExecutionPolicy Bypass -File Editor\windows\build.ps1` (core DLL, tests,
CLI, then the self-contained app in `build\editor-windows\`).

UI checks drive the real window with real input and exit with the number of failed checks:
`END Editor --ui-check <zh> <base> <map> <template> <save name> <game app> <out.txt>` (macOS, also
`--ui-check-mapobjects` for the map objects flow, `--ui-check-map-properties` for the map's name and strings,
`--perf`, `--snapshot`, `--map-snapshot`, `--gif`), and `END Editor.exe --ui-check ...` (also
`--ui-check-mapobjects`, with screenshots) on Windows. Run them on a machine or VM nobody is using, never on someone's working desktop.
`Editor/README.md` has the full option list and a **Test coverage** table: every user-facing
feature and what checks it. Update that table when you add a feature.

## Tests and CI

- **Unit tests** (`.github/workflows/unit-tests.yml`, pushes to master and dev, manual runs on a PR's
  branch): `Tests/Catch2` and `Editor/core`.
  ```bash
  cmake -S Tests/Catch2 -B build/unit-tests -DCMAKE_BUILD_TYPE=Release
  cmake --build build/unit-tests && ctest --test-dir build/unit-tests --output-on-failure
  ```
- **Engine unit tests** (`Tests/Engine`, `TESTING.md` "Engine Unit Tests"; Woodpecker's `engine-unit-tests` step): engine
  classes linked from the game's library, with fakes through their constructors. In the game's build tree:
  ```bash
  cmake --preset macos-vulkan -DEND_BUILD_ENGINE_TESTS=ON
  cmake --build build/macos-vulkan --target z_engine_tests && build/macos-vulkan/Tests/Engine/z_engine_tests
  ```
- **macOS checks run locally before every push.** GitHub's hosted macOS runners often never
  start a job (it fails after 15 minutes, "not acquired by Runner"). Do not wait for them: build
  and run the affected macOS tests (unit tests, `Editor/core`, the mac client build) on the
  development Mac before pushing, headless, and report that result. A hosted macOS job that was
  never picked up is not a test failure. (A project CI of our own comes later.)
- **Replays, locally** (headless, throwaway profile, logs in `logs/replay-tests/`, exit code =
  failed replays): `scripts/qa/replays/run-replay-tests-macos.sh [GeneralsXZH.app] [dir]`,
  `run-replay-tests-linux.sh`, `run-replay-tests-windows.ps1 -Game <exe>`. A replay passes only
  if CRCs were actually compared and none mismatched.
- **LAN games, headless** (`-lanTest`, `Core/GameEngine/Include/Common/LanTest.h`): game instances meet in the stock
  LAN lobby, the map goes to the joiners, the game runs on the real network code and each instance prints its logic
  CRCs. `scripts/qa/network/run-lan-tests-linux.sh <END binary> <end-editor-cli>` (Linux, Docker: one container per
  player on a bridge network; the CI's Linux job runs it) plays the Hormuz map with 2 and 4 humans and an observer.
  Across machines, start one instance per machine with `-lanTestLocalIP` (see `docs/WORKDIR/support/LAN-GAMES.md`).
- **The game on Windows without the gaming PC**: the Parallels VM "Windows 11 (2)" runs the CI's
  Windows build (x86, emulated on ARM64). `scripts/qa/windows-vm/install-game.sh` puts the newest
  build into the VM (`C:\endgame`, `BUILD.txt` names its commit); `run-test-map.sh <map.endmap>
  [game arguments]` plays a map there headless with the Mac's game data and prints its `TEST_MAP`
  lines. A check that asks for "the same logic CRC on the three platforms" runs Windows this way
  when the gaming PC is off; "no game build in the VM" is not a reason to skip it.
- **No VM sound on the owner's speakers**: the owner works on this Mac. Start the Tart VM only as
  `tart run gui-sandbox --no-graphics --no-audio` (without `--no-audio` the game's sound plays out of the Mac);
  a VM already running with sound: mute it with `ssh admin@<ip> osascript -e "set volume output muted true"`.
  Parallels VMs keep their sound device off. Stop the VM when your checks are done.
- **Cross-platform Replay Tests** (`.github/workflows/replay-tests-crossplatform.yml`): on every
  push to master or dev (and manual dispatch) it builds Zero Hour on self-hosted Windows x86, macOS
  arm64 and Linux x86_64 runners, plays `Tests/replays/macos` on each, and fails unless every
  platform computed the same CRC sequence and the same name key table. **Keep it green: the
  replays must stay in sync on all platforms.** These jobs run on private machines that hold
  game data, so never add a `pull_request` or `pull_request_target` trigger to it.
- **To analyse a replay** (what happened, who killed what where, when, which commands), use the trace:
  `scripts/qa/replays/trace-replay-macos.sh <replay.rep> [out.trace.sqlite]` (the installed END.app,
  headless, a throwaway profile, ~20 s for a 30 minute game), then `scripts/qa/replays/trace_summary.py`
  (overview, timeline, deaths, map image, any SQL) or `trace_text.py --brief` for text. Do not build a
  logging copy of the game for it; when the trace lacks an event, add it to `ReplayTrace` (read only: it
  must never change the logic, the trace replays in `Tests/replays/trace-replays.json` check the CRCs).
- **Replays from saves**: a skirmish continued from a save is recorded as a replay that holds the save
  (`GENSAV`, `GeneralsMD/Code/GameEngine/Include/Common/ReplayStart.h`); replays of new games keep EA's
  format. The runners record and play the ones in `Tests/replays/save-start-replays.json` at run time
  (`Tests/replays/macos/README.md`, "Replays that start from a save").
- Re-base the test replays (`Tests/replays/macos/README.md`) only after a deliberate change of
  the simulation or the CRC format, never to make a failing change pass.
- `ci.yml` and the `build-*.yml` / `release.yml` workflows are inherited from GeneralsX; some of
  their jobs only run in `fbraz3/GeneralsX`.

### CI pipelines

- Woodpecker (https://ci.endrts.com) has **auto-cancel off on purpose**: every push is checked,
  and the runners (one Windows, one macOS) queue the rest.
- When you push a commit that makes your own earlier pipeline pointless (a newer commit on the
  same branch, an intermediate merge followed at once by another push), cancel the old one with
  `scripts/ci/cancel_pipelines.py`: no arguments lists running/pending pipelines, `--cancel N...`
  cancels by number, `--superseded-on BRANCH` (or `pull/N`) cancels all but the newest on it;
  `--github` does the same for GitHub Actions runs (run ids, per workflow); `--dry-run` shows first.
  The Woodpecker token stays on the server (the script goes through `ssh generals`); never print it.
- Do not cancel other agents' pipelines unless they are clearly superseded on the same branch.
- The newest commits of `master` and `dev` are always fully checked: the script never cancels their pipelines, and
  an older pipeline of those branches only with `--force-protected` when a newer one of the same branch exists.
- **Pull requests get no CI by themselves** (a PR may be a stranger's code, and the CI runs on the owner's machines
  with his game data). Start it by hand on the PR's branch: Woodpecker "Run pipeline" (event `manual`) at
  https://ci.endrts.com, `gh workflow run unit-tests.yml --ref <branch>` and `gh workflow run ci.yml --ref <branch>`
  (`replay-tests-crossplatform.yml` too for game logic). A fork's PR is never started as is: read it first
  (docs/HOWTO/END-RELEASE.md, "Branches and pull requests"). Never add a `pull_request` or `pull_request_target`
  trigger to any workflow, GitHub's or Woodpecker's.

## Rules

### Git

- **Branches (since END 0.1.5, 16/12/2026; details in `docs/HOWTO/END-RELEASE.md`)**: `dev` is the default branch
  and gets all work; `master` holds releases only (tags `vX.Y.Z`). Never create `main`.
- **Never push to `master` or `dev` directly.** Work on a feature branch (or worktree) from `fork/dev`, push it to
  `fork`, open a PR into `dev` (`gh pr create --base dev`), start its CI by hand (Tests and CI, "CI pipelines").
- **Who merges a PR into `dev`**: you, with a plain merge commit (`gh pr merge <n> --merge`), when its CI is green
  and the task is technical. A PR whose result the owner has to see and approve himself (how something looks or
  feels, balance, a map he plays) waits for his OK; say so in the PR and in your report. Never merge other people's
  PRs without the owner's OK.
- **A release** is a PR from `dev` into `master` that always waits for the owner's OK; after the merge, tag the merge
  commit `vX.Y.Z` (annotated) and push the tag.
- Push to the **`fork`** remote (fnc12/END, renamed from fnc12/Generals-Mac-iOS-iPad on 04/12/2026). **Never push to `origin`**
  (the upstream iOS repo), `generalsx` or `superhackers`; those are for fetching only.
- Others land work in parallel: keep your branch current by fetching and **merging** `fork/dev` into it, never
  discard their commits.
- **Commits are a chain: never rewrite it.** No `rebase`, no `squash` (nor squash-merge, `reset --soft` over
  several commits, `commit --amend`/fixup of a pushed commit), no `push --force` / `--force-with-lease`,
  unless the owner explicitly asks for that exact operation. Commits are free: fix a mistake with a new commit.
- Commit messages: Conventional Commits, `type(scope): subject` (`feat`, `fix`, `docs`,
  `refactor`, `perf`, `test`, `build`, `ci`, `style`, `chore`; scopes like `editor`, `win32`,
  `audio`, `replays`, `ios`). The body says why. End with the attribution lines your session
  gives you (`Co-Authored-By: ...`, `Claude-Session: ...` for Claude Code).
- Use `gh ... --body-file <file>` for PR and issue bodies (no literal `\n`).

### Maps that share mechanics

- "Straight to Hormuz" (`scripts/qa/maps/hormuz/`) and "Bay of Pigs" (`scripts/qa/maps/bay_of_pigs/`, a user map
  before END 0.1.6), both shipped inside the game in `EndMaps.big`, are built from the same shared map data: the tech shipyard and the
  naval objects (`scripts/qa/maps/shipyard/`: `map.ini`, `map.str`, `ai_additions.py`), the builders' shared helpers
  (`hormuz/build_hormuz_map.py`, which Bay of Pigs reuses) and the editor core that writes them.
- **A change to any of it is done only when BOTH maps are rebuilt, tested and delivered**:
  `run-shipyard-tests-macos.sh`, `run-hormuz-map-tests-macos.sh` and `run-bay-of-pigs-map-tests-macos.sh` all pass,
  then `scripts/qa/maps/deliver_maps.sh --check` puts both into the owner's games (gaming PC: `EndMaps.big` into
  `D:\END\Game`; this Mac: `EndMaps.big` into `/Applications/END.app`; the old user map copies of Bay of Pigs are
  removed so it is not listed twice). Never fix one map and leave the other: on 15/12/2026 the shipyard's guard tower was
  removed, Bay of Pigs got the fix, and the PC's game kept the old Hormuz with the tower from the release's EndMaps.big.
- A running game is never touched: the script leaves the files in staging (exit code 3) and says so; report it
  and deliver again when the game is closed.
- Dev and master builds carry their own `EndMaps.big`: GitHub's `windows-x86-GeneralsXZH.zip` (`ci.yml`, jobs `end-maps`
  and `windows-game-maps`) and the Mac's `/Applications/END.app` (`scripts/tooling/update-end-apps-macos.sh`).
  Installing such a build over a release replaces `EndMaps.big` too (copy every file with `Copy-Item -Force`).

### Game data and assets

- **Never commit EA game assets**: no `.big` files or their contents, no files from a game
  install or Steam (INI, maps, models, textures, audio, videos from the game), no `game-data`
  folders. Tests make their own small fixtures (`Editor/core/tests/test_map_writer.h`) or read
  the data from the machine at run time. CI artifacts carry only CRCs, summaries and result lines.
- The editor never writes inside the game folders; saved maps go to the user data folder.

### Determinism (game logic)

- Rendering, audio, input and platform changes must not change game logic or its CRC. If a
  change touches logic, run the replay tests before merging.
- Never key a new name (`NAMEKEY`, `nameToKey`) during engine init before the game data is
  loaded: name keys are handed out in order of first use, so it shifts every later key and
  desyncs replays and games across builds and platforms (see `docs/WORKLOG/2026-11-DIARY.md`).
- Debug builds (`RTS_BUILD_OPTION_DEBUG=ON`) do not match release CRCs; test replays with release.

### Platform isolation

- Platform code lives in `Core/GameEngineDevice/` and `Core/Libraries/Source/Platform/`. No
  Win32, Cocoa, UIKit or X11 calls in game logic.
- Zero Hour (`GeneralsMD/`) is the primary target. Port a change to `Generals/` when it is
  platform or shared code and clearly applies; keep Zero Hour-only gameplay out of it.
- Never edit fetched dependencies in `build/_deps/`; fix them in their fork or as a patch in
  `Patches/`.
- Linux is case sensitive: include paths must match the file names exactly.

### The editor follows the engine

- **The editor mirrors the engine's logic and names.** What the engine distinguishes, the editor
  distinguishes the same way (a dying object vs one removed from the world, `KindOf`,
  `ObjectStatus`, death types, modules), and the UI uses the engine's own term (a property is
  shown as "KindOf", not renamed). Code style may be rewritten as often as we like; the logic
  and the vocabulary stay the engine's, so the editor fits the rest of the code and what a map
  author learns there is true in the game. Don't take concepts from other games (WC3 is only a
  reference for editor UX) and don't invent our own.
- **Every engine term in the UI gets a small "?" help**: hover or click shows what it is in the
  engine, in plain words (and where it comes from: an INI field, a flag set). The editor is made
  for people who have never read the engine code.
- **Everything a person can do in the editor, an AI can do through text.** Every editing feature
  (creating a map, terrain, water, areas, objects, triggers, saving, Play) is a core command
  reachable through the agent server (`Editor/README.md`, "Agent server"), not only through the
  clients' mouse UI. Users connect the editor to their own AI and build a map by describing it.
  A feature without its agent command is not done.

### END Editor C++ core style

These rules apply to all C++ in the project, the game engine included (see "Engine code
conventions" for how existing engine code moves towards them).

- **SQLite: one pinned build, never the system's**, on every platform (Apple included):
  `cmake/sqlite.cmake` (the amalgamation at a pinned version and SHA-256, fixed options, the static
  library `end_sqlite3`). The editor core and both clients use it (macOS links the same static
  library, WPF loads `end_sqlite3.dll` built from it); the game's future EndMap library links the
  same target. Never `find_package(SQLite3)`, `-lsqlite3`, `import SQLite3` or a NuGet `e_sqlite3`.
  Updating SQLite = changing that one file on purpose, then the core tests and UI checks.
- The store is read and written **only through sqlite_orm** (`core/src/storage.h`). No raw SQL
  text. One row is a `select(..., limit(1))`; counts and aggregates are queries, not loops.
- **Iterate, don't collect**: walk rows, files and INI blocks with iterators or visitors instead
  of building a vector first.
- No needless allocations or copies: pass by reference or view, move, reserve when the size is known.
- **`enum class` only**, no plain `enum` in new code.
- **`using`, never `typedef`**: `using KindOfMaskType = BitFlags<...>;`. A `typedef` met in code
  you are changing may be turned into `using` (the same type, no behaviour change).
- **`std::array`, never a C array** of fixed size: `std::array<Int, 4> values;`, not
  `Int values[4];`. A C array has nothing `std::array` lacks, and it loses its size when passed.
  A C array met in code you are changing gets converted (keep the layout where it is saved or
  sent: a `std::array` of the same element type has the same size).
- A closed set of alternatives is a **`std::variant` of typed structs** (commands, jobs, Dict
  values, W3D file kinds), not a tag plus loosely typed fields.
- **Ownership: no `new`/`delete`.** Values and `std::variant` wherever possible; a recursive
  type (an expression whose binary operator holds two expressions) cannot hold itself by value,
  so the recursive member is a `std::unique_ptr` (or a container), and only there. Not
  `unique_ptr` everywhere. This applies to new engine code too.
- **References, not pointers, where null is not expected.** A parameter, return value or
  field that must always refer to an object is a reference (`const Object& object`), not a
  pointer. A pointer only where nothing else technically works (a nullable value, a C ABI, a
  rebindable member, storage such as `std::unique_ptr`). Where a pointer has to exist, check
  it for null once, right where it is first used, then make a reference and pass the
  reference on to every function after that. Applies to engine code too (existing pointer
  parameters get fixed when touched).
- **Strings: classes, not pointers.** A function that looks at a string takes and returns
  `std::string_view`; one that owns or moves a dynamic string uses `std::string`. No
  `const char*` parameters or return values unless nothing else works (a C ABI), and no
  `const std::string&` parameters (take `std::string_view`). Existing code written otherwise
  is wrong and gets fixed when touched.
- **Names read like a book: no abbreviations**, locals and parameters included. `BinaryOperation`,
  not `BinaryOp`; `expression`, not `expr`; `productionUpdateInterface`, not `pu`. Only
  abbreviations that are universal and old survive (the standard library's own). Long is fine.
- **A parameter or field of a custom type is named after its type**, lower camel case:
  `const BinaryOperation& binaryOperation`. Several of the same type get a distinguishing word in
  front: `leftBinaryOperation`, `rightBinaryOperation`. The same for every variable (locals,
  pointers and references included) whose type is one of the project's own classes, the engine's
  too: `Object* shooterObject`, not `shooter`; `Team* attackerTeam`; `Drawable* targetDrawable`.
  Builtin and std types are not marked (`Real reach`, `std::string name`).
- **No prefixes that encode the kind of a name** (`m_`, `s_`, `_`, Hungarian). A member is named
  plainly and used through `this->` (`this->queueData`, not `m_queueData`). In engine code an
  `m_x` member becomes `x` only when every use of it is renamed in the same change; one used in
  files the change does not otherwise touch keeps its name (no cascade).
- **Braces always**: every `if`, `else`, `for`, `while` and `do` body is a `{ }` block, even a
  single statement, tests included. clang-format adds them (`InsertBraces: true`).
- **One declaration per statement**: never `int a = 0, b = 0;`.
- **Blank lines**: at least one empty line between any two declarations of structs, classes, enums
  and functions (also between member functions). Never glue them together.
- **Enums: one enumerator per line.**
- **One type per file.** Each struct, class and enum lives in its own header named after it
  (`check_options.h` holds `CheckOptions`); no headers that pile up many types.
- **Avoid free functions** for real work: put it in a class named after the job (`Checker` with
  `check()`), and pass an instance to whoever needs it, even when it has no state, so it can be
  mocked. A file `checker.h` must hold a class `Checker`. Small utility helpers may stay free.
- **No `static` member functions when a non-static one would do.** We write objects: a member
  function that could be static is still an ordinary member function called on an instance.
- **No classes made only of static functions** (the C#/Java habit). If there is no object, write
  free functions instead; that is the case where free functions are right. When a real reason to
  make it a class appears later (state, mocking, a job of its own), refactor it into one.
- **Member functions are defined in the `.cpp`, not in the header**, unless there is an explicit
  reason (a template, a `constexpr` the header needs). Bodies in headers cost compile time for every
  includer. Small structs with a defaulted `operator==` are fine.
- **`override` without `virtual`**: an overriding member function is written `... override`, never
  `virtual ... override`. Write the shortest form that has no abbreviations and nothing redundant.
- **Ternary operator only for a one-line choice**; when it does not fit on one line, write
  `if`/`else`. Prefer `if`/`else` in general.
- **Container access with `.at()`**, not `[]`, wherever possible: an out-of-range index must throw,
  never be undefined behaviour.
- **The goal is the whole repository in this style**, reached the way formatting is: file by file,
  through the files changes touch (see "Engine code conventions").
- **Source positions are not part of a model node.** A node holds only its meaning; a position is
  an artifact of the node's text form. Wrap the node, and every child of it that has a position,
  in a template like `template<class T> struct Spanned { SourceSpan sourceSpan; T node; };`
  (`std::vector<Spanned<Expression>>`, `std::unique_ptr<Spanned<Expression>>`, ...), never a
  parallel tree of positions addressed by index. Its `==` compares everything, positions included
  (never an `==` that ignores a field); a comparison of meaning alone is a separate, named one
  (`compareNodes`), written once in a class that walks the children.
- Commands are **parsed once at the C ABI boundary** into typed values; a malformed command is
  refused with its error before anything runs, and the rest of the core sees only typed values.
- Format with clang-format and the repository's `.clang-format`: `Editor/format.sh` (in place) or
  `Editor/format.sh --check` for the editor's folders, `scripts/format-changed.sh` for any
  change (see "Formatting" below).
- The core is not thread safe: each client calls it from one serial queue of its own, never the
  UI thread (`macos/CoreQueue.swift`, `windows/EndEditor/Core/CoreQueue.cs`, `linux/src/core/core_queue.cpp`). Long work is done a
  slice per `end_editor_update()`.
- **Networking in the editor** (a server, any client connection): use **libhv**, asynchronous
  only, no extra thread; its event loop is advanced inside the core's tick
  (`end_editor_update()`). No synchronous requests.

### Formatting

- **Every C or C++ file you touch (`.h .hpp .c .cpp .inl`) is formatted entirely** with the
  repository's `.clang-format` (sqlite_orm's style, v1.9.1), whatever folder it is in and however
  small the change. The code base reaches one format this way, file by file; never format files
  the change does not touch (an unreviewable diff).
- **Commit the pure formatting first, as its own commit, before the meaningful change**
  (`style: format <files> with .clang-format`), so the review of the change itself stays readable.
  Flow: `scripts/format-changed.sh` on the files you are about to edit (or on the finished change,
  then split), commit that, then make and commit the change.
- `scripts/format-changed.sh` formats every C or C++ file changed since the merge base with
  `fork/dev` (or a given base: `scripts/format-changed.sh <base>`), in the working tree, untracked
  files included; `--check` changes nothing and fails on unformatted files. Linux CI
  (`.woodpecker/linux.yaml`, step `format`) runs `--check` on the files each push changed (a manual run on a feature branch:
  everything since its merge base with `dev`).
- One clang-format version everywhere: LLVM 21 (Homebrew `llvm` on the Mac; CI pins 21.1.8). The
  script refuses another major version.
- `InsertBraces: true` (clang-format 15 or newer) puts the braces of "Braces always" into every
  file it formats; like the rest of the format it reaches only the files a change touches.
- `SortIncludes` and `ReflowComments` stay `false`: EA's headers depend on their include order and
  their comments on their line breaks. A block that must keep its hand layout (a table, a macro
  list) goes between `// clang-format off` and `// clang-format on`. Vendored files are listed in
  `.clang-format-ignore`.

### Engine code conventions

- **Leave each engine file a little better, one step at a time.** When a task makes you edit an
  engine file (a first-tier file: one the task itself needs changed), format it entirely
  (see "Formatting") and also make at least one style fix from the rules above in that file, when
  possible: the cheapest one (an `enum` to `enum class`, an enum moved to its own header, a free
  function moved into a class, a `const char*` parameter to `std::string_view`, an `m_x` member
  to `this->x` with all its uses, an abbreviated local such as `pu` given its full name, ...). Files you
  only touch because that fix ripples into them (second tier) get only the change the ripple needs
  plus their formatting, no style fixes of their own. Not more than that: new features come first,
  the rewrite of EA's code is aesthetic and must not slow them down. A style fix must not change
  behaviour (replays stay in sync); keep it in its own commit or clearly named in the message,
  after the formatting commit.
- Annotate engine changes: `// END @keyword author DD/MM/YYYY Description`, with
  `@bugfix`, `@feature`, `@performance`, `@refactor`, `@tweak` or `@build`. Code taken from an
  upstream PR names the PR.
- Our own comments start with `END`, never `GeneralsX`: `// GeneralsX @...` tags belong to upstream
  GeneralsX authors and are left as they are; do not copy that prefix into new END code.
- English only in code, comments and docs.
- Fix causes, not symptoms. No empty stubs, empty catch blocks or commented-out code.

## Docs and worklog

- Record notable work in the monthly diary `docs/WORKLOG/YYYY-MM-DIARY.md`: newest entry first,
  under a `## DD/MM/YYYY` heading, with what changed, why and how it was checked.
- Plans and reports go into `docs/WORKDIR/` (`planning/`, `lessons/`, `support/`, ...), user
  guides into `docs/HOWTO/`. Nothing new directly in `docs/`.
- The editor's state, commands and checks are documented in `Editor/README.md`; keep it current.

## Upstream sync

Upstream fixes come from GeneralsX (`generalsx` remote) and TheSuperHackers (`superhackers`):
fetch, merge into a branch, fix conflicts, run the unit and replay tests, then a PR into
dev. Keep our platform and END changes; take upstream game logic unless it breaks the
replays.
