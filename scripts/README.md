# Scripts Directory

This folder is organized by function for easier maintenance and discovery.

## Directory Structure

### `build/` - Build & Deployment Scripts per Platform

#### `build/linux/` - Linux & Docker Build
Scripts for Linux native and Docker-based builds:
- `build-linux-appimage-generals.sh` - Package GeneralsX as AppImage (portable single-file Linux distribution)
- `docker-configure-linux.sh` - Configure CMake for Linux build
- `docker-build-linux-zh.sh` - Build Zero Hour (END) for Linux
- `docker-build-linux-generals.sh` - Build GeneralsX (base game) for Linux
- `docker-build-mingw-zh.sh` - Cross-compile Windows .exe via MinGW in Docker
- `build-linux-appimage-zh.sh` - Package Zero Hour (END) as AppImage (portable single-file Linux distribution)
- `bundle-linux-zh.sh` - Bundle compiled binaries
- `deploy-linux-zh.sh` - Deploy to runtime directory
- `run-linux-zh.sh` - Launch the game windowed

#### `build/macos/` - macOS Build
- `build-macos-zh.sh` - Configure + build Zero Hour (END)
- `build-macos-generals.sh` - Configure + build GeneralsX
- `bundle-macos-zh.sh` - Bundle app
- `bundle-macos-generals.sh` - Bundle app
- `deploy-macos-zh.sh` - Deploy binaries
- `deploy-macos-generals.sh` - Deploy binaries
- `run-macos-zh.sh` - Launch the game

#### `build/windows/` - Windows Build (Pending)
Reserved for modern Windows toolchain (VS2022 + SDL3 + DXVK + MiniAudio)

### `env/` - Environment Setup

#### `env/docker/` - Docker Configuration
- `docker-build-images.sh` - Build pre-configured Docker images (Linux + MinGW)
- `docker-install.sh` - Docker environment validation

#### `env/cache/` - Compiler Cache
- `setup_ccache.sh` - Configure ccache (GCC/Clang)
- `test_ccache.sh` - Test ccache functionality
- `setup_sccache.ps1` - Configure sccache (Windows)
- `test_sccache.ps1` - Test sccache functionality

### `tooling/` - Code Analysis & Utilities

#### `tooling/update-end-apps-macos.sh` - END apps from dev on the development Mac
Keeps `/Applications/END.app` (the game, Zero Hour, bundle id `studio.fnc.end`) and
`/Applications/END Editor.app` (`studio.fnc.end-editor`) at the latest `fork/dev` (since 16/12/2026; before, `fork/master`), so the owner
always plays and tests what was merged into dev, starting both from Launchpad or Spotlight ("END"). Their
version (Finder > Get Info, About) is `<commit date>-<short commit>`, the full commit is the
`ENDCommit` key of `Info.plist`. The editor's Play button starts `/Applications/END.app` by default.

- The LaunchAgent `studio.fnc.end-apps-update` (`~/Library/LaunchAgents/studio.fnc.end-apps-update.plist`)
  runs it every 10 minutes and at login. Install or reinstall it with
  `scripts/tooling/update-end-apps-macos.sh --install-agent`; it then runs the copy of the script in
  its build clone, which follows dev (`END_APPS_BRANCH` in the settings file chooses another branch).
- A run fetches dev into its own clone, `~/GeneralsX/var/end-apps-build.noindex/src` (build dirs,
  staged bundles and build logs next to it; `.noindex` keeps them out of Spotlight), and returns at
  once when that commit was already handled. Otherwise it rebuilds what changed since the installed
  bundle's commit (the game for engine and build changes, the editor for `Editor/`, `cmake/` and
  `EndMap`/`EndTriggers`), incrementally, with `nice -n 15 taskpolicy -c utility -d throttle` and 4
  jobs (`END_APPS_JOBS`), then swaps the new bundle in with rename. While an app runs, its new
  bundle stays staged and the first run after it quits swaps it in. A failed build keeps the
  installed app and is retried only on a newer commit. One run at a time (a lock in `state/`).
- The game's bundle gets END's official maps made from its commit, as the release has them:
  `Contents/Resources/EndMaps.big` ("Straight to Hormuz", "Pripyat V3", `release/build-end-maps.sh` with an
  `end-editor-cli` built in `build/editor-cli` of the clone, from the Mac's game data in `~/GeneralsX`).
  So a change of the shared map data (`qa/maps/`, `Editor/core/`) rebuilds the game's bundle too.
- Settings: `~/GeneralsX/var/end-apps-update.env` (sourced; `VCPKG_ROOT`, `VULKAN_SDK` for
  `build/macos/build-macos-zh.sh`).
- Log: `~/GeneralsX/var/end-apps-update.log` (rotated at 2 MB), one build log per app and commit in
  `~/GeneralsX/var/end-apps-build.noindex/logs/`. `--status` prints the installed and staged commits.
- Stop: `launchctl bootout gui/$(id -u)/studio.fnc.end-apps-update` (or `--uninstall-agent`, which also
  removes the plist; the apps stay). Update now: `launchctl kickstart gui/$(id -u)/studio.fnc.end-apps-update`;
  rebuild and reinstall even an already handled commit: `update-end-apps-macos.sh --force`.
- Tests of its paths (with `END_APPS_INSTALL_DIR`, `END_APPS_STATE`, `END_APPS_STAGED`, `END_APPS_LOG`
  pointing at a scratch folder): `END_APPS_BASE_COMMIT=<older commit>` pretends the installed bundles
  are that old, `END_APPS_FAKE_RUNNING="game editor"` treats the apps as running,
  `END_APPS_FAKE_BUILD_FAILURE="game editor"` makes their builds fail.

#### `tooling/clang-tidy/` - Custom clang-tidy Plugin
- `plugin/` - Custom clang-tidy checks source (C++ checks for AsciiString, Singleton patterns)
- `run.py` - Unified clang-tidy runner with batch processing and quiet output

#### `tooling/cpp/maintenance/` - C++ Code Maintenance
Utilities for large-scale code refactoring and fixes:
- `fix_*.py` - Targeted fixes (matrix conversions, water rendering, noise, debug logging, Windows API)
- `monitor-dxvk-build.py` - DXVK build monitoring tool
- `*_refactor_*.py` - Code transformation scripts (string classes, etc.)
- `remove_*.py` / `replace_*.py` - Include guard and pragma cleanup
- `unify_move_files.py` - Move files between Generals/GeneralsMD/Core with CMakeLists.txt updates

### `qa/` - Quality Assurance & Testing

#### `qa/maps/deliver_maps.sh` - both naval maps into the owner's games (gaming PC and this Mac)
Rebuilds "Straight to Hormuz" (`EndMaps.big`, with the community map "Pripyat V3") and "Bay of Pigs" from the tree and installs them: on the
gaming PC `EndMaps.big` over `D:\END\Game`'s own and Bay of Pigs into both user map folders
(`qa/maps/deliver_maps_to_pc.ps1` there), on this Mac `EndMaps.big` into `/Applications/END.app` and
Bay of Pigs into the user map folder; every copy checked by its SHA-256. A running game is never
touched: the files wait in `D:\END\staging\` or `~/GeneralsX/var/end-maps-staged/` (exit code 3).
`--check` plays both maps headless on the PC; `--pc-only`, `--mac-only`; `MAPS_FROM=<folder>`
installs files built before. Run it after every change of map data the two maps share (AGENTS.md).

#### `qa/replays/` - Replay Tests and Replay Traces
- `run-replay-tests-macos.sh` / `run-replay-tests-linux.sh` / `run-replay-tests-windows.ps1` - Play the test
  replays headless (also with a save in the middle, `Tests/replays/save-games.json`, and with `-replayTrace`,
  `Tests/replays/trace-replays.json`) and require the replay's CRCs.
- `trace-replay-macos.sh <replay.rep> [out.trace.sqlite] [game arguments]` - **To find out what happened in a
  replay.** Plays it headless with the installed `/Applications/END.app` (or `END_APP=<GeneralsXZH.app>`) and a
  throwaway profile (your maps are copied, nothing of yours is written) and writes a SQLite database of the game
  (`-replayTrace`, `GeneralsMD/Code/GameEngine/Include/GameLogic/ReplayTrace.h`): players, every object (type,
  owner, position, producer), deaths (killer object and player, DeathType, the END areas), captures, completed
  constructions, upgrades, sciences, ranks, special powers, the human players' commands decoded, money, END
  trigger variables, states, errors, radar events and messages, CRCs, defeat and victory. A 30 minute game takes
  about 20 s and 1.5 MB. Options passed on: `-replayTracePositions <frames>` (positions of all moved objects),
  `-replayTraceMoney <frames>` (default 900), `-replayTraceTerrain <cell>` (the script passes 100),
  `-replayTraceAll` (projectiles too). Linux/Windows: the same game arguments,
  `<game> -headless -replay <file.rep> -replayTrace <out.trace.sqlite>`.
- `trace_summary.py <trace.sqlite> overview|timeline|deaths|map <png>|sql "<query>"` - SQL over a trace: the
  game in numbers, a timeline per N minutes, deaths per area and player, a map image of deaths and radar
  events. The tables: `Core/Libraries/Source/ReplayTraceStore/src/schema.h` (or `sqlite3 <trace> .schema`).
- `trace_text.py <trace.sqlite> [out.txt] [--brief] [--without tables] [--skip-kind KindOf,...]` - The trace as
  compact text (one event per line, frame first, `#ObjectID`, a legend at the top) for diffs between engine
  versions and for reading; `--brief` leaves out debris, hulks, poison fields and CRCs (a 30 minute game:
  ~230 KB, ~90k tokens; all of it ~740 KB, ~290k tokens). Prefer SQL for questions.
- Later, not yet: a logic-only command-line binary (no client, audio or render) would play a replay faster
  still; it waits for the app-context refactor (the `The*` globals, and the logic reads model bones from the
  client).

#### `qa/display/` - Resolution Change
- `run-resolution-change-windows-vm.sh <out dir under ~> <start "W H"> <target "W x H"> [timeout|ok] [windowed|fullscreen]`
  - Changes the resolution through OPTIONS in the Windows game of the Parallels VM "Windows 11 (2)" (installed by
  `qa/windows-vm/install-game.sh`), with `-shellClicks` (the same menu path a player clicks), and checks: the new
  mode presents frames, the "keep this resolution?" dialog counts down, without an answer the old mode and
  Options.ini's value come back, with OK the new one stays. Captures the VM's screen from outside (`prlctl
  capture`) in the new mode and after the answer, and copies the game's own screenshots. `GAME_ARGS`,
  `GAME_OPTIONS` (Options.ini lines, `;` between them) and `GAME_ENV` (`NAME=value;...`) are passed on. It takes the VM's screen: only in the VM,
  never on someone's desktop, so no CI runs it. Exit code: failed checks.

#### `qa/menus/` - Menu Checks
- `run-map-dialog-checks-gui-sandbox.sh <END.app or GeneralsXZH.app with EndMaps.big> <out dir> ["W H" ...]` - runs
  `run-map-dialog-checks-macos.sh` in the gui-sandbox Tart VM at each size (default 1920 1080 and 2560 1440; the VM's
  display must be as big) and copies its logs and screenshots back. The checks drive the real skirmish menus windowed
  with `-shellClicks` (clicks and keys through the input, `@state` reports): the "Select Map" dialog is modal (a click
  on an AI player's difficulty or a check box behind it changes nothing) and covers the screen, Esc is Cancel, END Maps
  lists "Straight to Hormuz" and Official Maps does not, Enter accepts, START plays the chosen map; the last chosen
  tab is written to Options.ini and the dialog opens on it after the game is started again. The game takes the
  screen: only in the VM, never on someone's desktop, so no CI runs it. Exit code: failed checks.
- `run-map-dialog-test-copy-checks-macos.sh <END.app with EndMaps.big> <out dir> [width height]` - the map dialog's
  tabs for a player who updates END: a user data folder with the END Editor's Play test copy of Bay of Pigs
  (`Maps/__EditorTest/__EditorTest.endmap`), an old MapCache.ini still listing a removed user copy of it and the
  dialog's last tab Unofficial Maps. Unofficial Maps lists no Bay of Pigs, END Maps lists Bay of Pigs, Straight to
  Hormuz and Pripyat V3 once each; screenshots of both tabs. In the VM: `MENU_CHECKS=run-map-dialog-test-copy-checks-macos.sh
  run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1920 1080"`. Exit code: failed checks.
- `run-lobby-right-click-checks-macos.sh <END.app> <out dir> [width height]` - right clicks on the slot lists of the
  skirmish and LAN game setup with the real mouse (`real-mouse/RealMouse.swift` posts the events at the HID level, at
  the lists' places in the game's window): a computer goes Easy, Medium, Hard, Easy, an open slot Closed and back, the
  faction, team and color lists to their next entry, the list never opens; the starting money ignores it, the left
  button still opens a list; the drop down arrows are 21 pixels times the layout's smaller scale. Screenshots before
  and after every click. In the VM: `MENU_CHECKS=run-lobby-right-click-checks-macos.sh
  MENU_CHECKS_DATA=scripts/qa/menus/real-mouse run-map-dialog-checks-gui-sandbox.sh <app> <out dir> "1920 1080" "1024 768"`;
  it switches the VM's screen to a 1x mode that holds the window and back. Exit code: failed checks.

#### `qa/smoke/` - Smoke Tests
- `docker-smoke-test-zh.sh` - Quick startup validation (expects crash, checks init output)
- `run-bundled-game.sh` - Test bundled binary after deployment
- `collect-flatpak-vulkan-wsi-report.sh` - Collect reproducible Flatpak Vulkan/XCB diagnostics for upstream runtime issues

### `legacy/` - Deprecated & Compatibility

#### `legacy/compat/` - Old Scripts
- `docker-build.sh` / `dockerbuild.sh` - Deprecated Docker wrappers
- `apply-patch-13-manual.sh` - Historical patch utility
- `promote-linux-attempt-to-main.sh` - Promotion helper (legacy)

### Deprecated: `cpp/` and `clang-tidy-plugin/`
Backward-compatibility wrappers. See their README files for migration info.

---

## Quick Start

### Docker Prerequisites

```bash
# Check Docker installation
docker --version

# macOS: Install Docker Desktop
brew install --cask docker
```

### First Linux Build

```bash
# 1. Build Docker images (one-time, ~5-10 min)
./scripts/env/docker/docker-build-images.sh all

# 2. Configure
./scripts/build/linux/docker-configure-linux.sh

# 3. Build
./scripts/build/linux/docker-build-linux-zh.sh

# 4. Smoke test (will crash; check logs)
./scripts/qa/smoke/docker-smoke-test-zh.sh

# 5. Deploy
./scripts/build/linux/deploy-linux-zh.sh

# 6. Run
./scripts/build/linux/run-linux-zh.sh -win

# 7. Optional: build AppImage package
./scripts/build/linux/build-linux-appimage-zh.sh linux64-deploy

# 7b. Optional: build AppImage package for base Generals
./scripts/build/linux/build-linux-appimage-generals.sh linux64-deploy

# 8. Optional: run AppImage with explicit asset paths
CNC_GENERALS_ZH_PATH="/path/to/GeneralsZH_or_GeneralsMD" \
CNC_GENERALS_PATH="/path/to/Generals" \
./build/GeneralsXZH-linux64-deploy-x86_64.AppImage -win
```

### macOS Build

```bash
# All-in-one (configure + build + deploy + run)
./scripts/build/macos/build-macos-zh.sh

# Or step-by-step:
./scripts/build/macos/build-macos-zh.sh --build-only
./scripts/build/macos/deploy-macos-zh.sh
./scripts/build/macos/run-macos-zh.sh -win
```

### Windows Cross-Compile (from Linux/macOS)

```bash
# Build Windows .exe via MinGW in Docker
./scripts/build/linux/docker-build-mingw-zh.sh

# Output: build/mingw-w64-i686/GeneralsMD/END.exe
# Test in Windows VM or Wine
```

---

## Docker Workflow

### Image Management

**`docker-build-images.sh [linux|mingw|all]`**

Builds pre-configured Docker images with all dependencies pre-installed (vcpkg, CMake, toolchains).

```bash
# Build both images (one-time setup, ~5-10 minutes)
./scripts/env/docker/docker-build-images.sh all

# Build specific image
./scripts/env/docker/docker-build-images.sh linux
./scripts/env/docker/docker-build-images.sh mingw
```

**Benefits**:
- ✅ 40-50% faster builds (no package installation per build)
- ✅ vcpkg shared volume (`~/.generalsx/vcpkg`)
- ✅ Image sizes: ~90MB (Linux), ~660MB (MinGW)
- ✅ Auto-detection (all build scripts check/build images if missing)

### Environment Variables

Scripts support customization:

```bash
# Custom Docker image base
export DOCKER_IMAGE="ubuntu:26.04"
./scripts/build/linux/docker-build-linux-zh.sh

# Flatpak PoC: inject newer libxcb/X11 libs from an external directory
export LIBXCB_POC_DIR="$PWD/flatpak/poc-libxcb"
./scripts/build/linux/build-linux-flatpak.sh linux64-deploy GeneralsMD

# Custom log directory
export LOG_DIR="my-logs"
./scripts/build/linux/docker-build-linux-zh.sh

# Verbose output
export VERBOSE=1
```

---

## VS Code Tasks

All scripts are integrated into VS Code tasks (Cmd+Shift+P → "Tasks: Run Task"):

| Task | Script | Description |
|------|--------|-------------|
| [Linux] Configure (Docker) | `build/linux/docker-configure-linux.sh` | Configure CMake |
| [Linux] Build GeneralsXZH | `build/linux/docker-build-linux-zh.sh` | Build Zero Hour |
| [Linux] Build GeneralsX | `build/linux/docker-build-linux-generals.sh` | Build base game |
| [Linux] Deploy GeneralsXZH | `build/linux/deploy-linux-zh.sh` | Deploy binaries |
| [Linux] Run GeneralsXZH | `build/linux/run-linux-zh.sh -win` | Launch game |
| [macOS] Build GeneralsXZH | `build/macos/build-macos-zh.sh` | Build + deploy + run |
| [macOS] Build GeneralsX | `build/macos/build-macos-generals.sh` | Build base game |
| [macOS] Deploy GeneralsXZH | `build/macos/deploy-macos-zh.sh` | Deploy binaries |
| [macOS] Deploy GeneralsX | `build/macos/deploy-macos-generals.sh` | Deploy binaries |
| [macOS] Bundle GeneralsXZH | `build/macos/bundle-macos-zh.sh` | Bundle app (.app + zip) |
| [macOS] Bundle GeneralsX | `build/macos/bundle-macos-generals.sh` | Bundle app (.app + zip) |
| Validate: Check Docker Prerequisites | Verify Docker works | Pre-flight check |

---

## Troubleshooting

### "Docker not found"
```bash
# macOS
brew install --cask docker

# Start Docker Desktop and verify
docker --version
```

### "Permission denied" on scripts
```bash
# Make all scripts executable
find . -name "*.sh" -exec chmod +x {} \;
```

### "Preset not found"
```bash
# List available CMake presets
grep '"name"' CMakePresets.json
```

### Build errors or lingering state
```bash
# Check most recent build log
cat logs/build_zh_*.log | tail -50

# Clean build (remove cached objects)
rm -rf build/linux64-deploy
./scripts/build/linux/docker-configure-linux.sh
./scripts/build/linux/docker-build-linux-zh.sh
```

### Docker image issues
```bash
# List Docker images
docker images | grep generalsx

# Remove and rebuild images
docker rmi generalsx/linux-builder:latest generalsx/mingw-builder:latest
./scripts/env/docker/docker-build-images.sh all
```

---

## Notes

- **No brew/apt installs** during build: Docker containers pre-install all dependencies
- **Logs auto-created**: `logs/` directory created automatically with descriptive names
- **Verbose output**: All commands echo to terminal + log file
- **Error exit**: Scripts use `set -e` (stop immediately on first error)
- **Backward compatibility**: Old script paths (`scripts/run-clang-tidy.py`, `scripts/cpp/`) still work; forward compatibility maintained
- **macOS bundle dylibs**: macOS bundle scripts include non-system linked dylibs discovered via `otool -L` (including Homebrew paths when linked)
- **macOS bundle toggle**: set `GX_BUNDLE_INCLUDE_EXTERNAL_DYLIBS=0` to disable external dylib scanning when producing smaller local test artifacts

---

## For More Information

- **Build System**: See [CMakePresets.json](../CMakePresets.json)
- **Phase 1 Details**: See [docs/WORKDIR/phases/PHASE01_IMPLEMENTATION_PLAN.md](../docs/WORKDIR/phases/PHASE01_IMPLEMENTATION_PLAN.md)
- **Docker Workflow**: See [docs/WORKDIR/support/DOCKER_WORKFLOW.md](../docs/WORKDIR/support/DOCKER_WORKFLOW.md)
- **Instructions**: See [.github/instructions/scripts.instructions.md](../.github/instructions/scripts.instructions.md)
