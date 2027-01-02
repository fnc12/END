# Making an END player release

How END's branches and pull requests work, how a release is made, how the player packages are built and what a
player gets. The packages workflow publishes nothing: it keeps the packages as its run's artifacts, and where they go
(a GitHub Release, a website) is decided separately.

## Branches and pull requests

Since END 0.1.5 (the owner's decision of 16/12/2026):

- **`dev`** is the default branch: all work goes there, only through pull requests. **`master`** holds the releases
  only: it changes only by a release pull request from `dev`, and every release commit on it has an annotated tag
  `vX.Y.Z` (`v0.1.0` to `v0.1.5` were tagged on 16/12/2026 on the commits the changelog's "Commits of" links end at).
- Work on a feature branch (or a worktree) from `fork/dev`, push it to `fork`, open a pull request into `dev`
  (`gh pr create --base dev --body-file <file>`). Keep it current with `dev` by **merging** `fork/dev` into it.
- **Woodpecker runs a pull request into `dev` or `master` by itself** (since 31/12/2026, the owner's decision of
  30/12): every workflow, the game data steps included, on each push to the pull request's branch. A pull request from
  a fork (a branch outside fnc12/END) is a stranger's code on the owner's machines (casablanca, the Mac, the gaming PC,
  with his game data): Woodpecker holds it until the owner approves it (repository setting "require approval: forks"),
  and whoever has write access reads the change first. A manual run ("Run pipeline" on a branch, event `manual`)
  still works for a branch without a pull request.
  - GitHub Actions stay manual: `gh workflow run unit-tests.yml --ref <branch>` and `gh workflow run ci.yml --ref
    <branch>` (`replay-tests-crossplatform.yml` too when the change touches the game logic). GitHub also asks for the
    owner's approval before a fork's pull request runs any workflow ("Require approval for all external contributors").
- **Merging into `dev`**: a plain merge commit only (squash and rebase merging are switched off in the repository's
  settings; never rebase or squash a branch, never push with `--force`). An agent merges its own pull request
  (`gh pr merge <n> --merge`) when the CI of its head commit is green and the task is technical. A pull request whose result the
  owner has to see and approve himself (how the game or the editor looks or feels, a map's balance) waits for his OK.
  Pull requests of other people are never merged without the owner's OK.
- Pushes to `dev` and `master` start CI by themselves (Woodpecker's five workflows, GitHub's `ci.yml`,
  `unit-tests.yml` and `replay-tests-crossplatform.yml`): only merged pull requests get there.
- The development Mac's `/Applications/END.app` and `END Editor.app` follow `dev`
  (`scripts/tooling/update-end-apps-macos.sh`).

## Releasing

0. Before the owner is asked "do we release X.Y.Z?", and before a build is put on his machines: the save corpus
   (below, "Saves of past releases") is green on that build: Woodpecker's Linux step `saves` on its commit.
1. On `dev` (by pull requests, as any change): raise `end-version.txt`, write the changelog entry (below).
2. A release pull request from `dev` into `master` (`gh pr create --base master --head dev`), titled
   `release: END X.Y.Z`. **It waits for the owner's OK**, always; then it is merged with a merge commit. That merge
   commit on `master` is the release commit.
3. Tag it and push the tag: `git tag -a vX.Y.Z -m "END X.Y.Z" <release commit> && git push fork vX.Y.Z`.
4. Build the packages from the release commit (the workflow below started on `master` or on the tag with an empty
   "ref", so SignPath signs it; macOS and Linux by hand from the same commit).
5. The changelog's "Commits of X.Y.Z" link ends at the release commit (`build_site.py` takes `latest.json`'s
   `commit` from it); when it can only be written after the merge, that fix goes into `dev` by a pull request.
   Publish (`website/publish.sh --release dist`).
6. Deploy the release's commit to the bot pool, or the online lobby shows its players no bot rooms:
   [END-BOT-POOL.md](END-BOT-POOL.md), "On every release" (the Linux build of the release commit, packed with the
   release's own `EndMaps.big`, `deploy-bot-runtime.sh`).
7. Upload the release to END's ModDB page, the same 6 files as on endrts.com: the game and the editor for Windows,
   macOS and Linux (`END-<v>-windows.zip`, `END-<v>-macos-arm64.dmg`, `END-<v>-linux-x86_64.tar.gz`,
   `END-Editor-<v>-windows-x64.zip`, `END-Editor-<v>-macos-arm64.dmg`, `END-Editor-<v>-linux-x86_64.tar.gz`), each in
   the category Full Version and with the mod's logo (ModDB requires it).
8. Never push to `master` directly, never move or delete a release tag.

## What a player gets

| OS | Download | Steps |
|----|----------|-------|
| Windows 10 1903+ / 11 | `END-<v>-windows.zip` | unzip anywhere, double-click `Game\END.exe` (until it is signed, SmartScreen: More info, Run anyway); the END Editor is in `Editor` next to it |
| macOS 14+ (Sonoma), Apple Silicon | `END-<v>-macos-arm64.dmg` | open the disk image, drag `END.app` onto Applications; signed with END's Developer ID and notarized, macOS asks once "Open?" |
| Linux x86_64 | `END-<v>-linux-x86_64.tar.gz` | unpack, `./install.sh` (the user Flatpaks of END in `Game` and of the END Editor in `Editor`), start "END" |

On Windows and Linux the game and the editor are one download: `END-<v>/Game` and `END-<v>/Editor` side by side. The
editor has no copy of END's official maps: it lists those of the END next to it (`Editor\..\Game`; the END Flatpak
installed with it; on macOS `END.app` beside `END Editor.app` or `/Applications/END.app`), else of the game chosen in
its Play Settings. The map editor alone, for an END the player already has (on endrts.com/editor/):

| OS | Download | Steps |
|----|----------|-------|
| Windows 10 1903+ / 11, 64-bit | `END-Editor-<v>-windows-x64.zip` | unzip next to END's `Game` folder as `Editor`, double-click `END Editor.exe` (self-contained .NET 8: nothing to install; unsigned: SmartScreen, More info, Run anyway) |
| macOS 14+, Apple Silicon | `END-Editor-<v>-macos-arm64.dmg` | open the disk image, drag `END Editor.app` onto Applications; Developer ID, notarized |
| Linux x86_64 | `END-Editor-<v>-linux-x86_64.tar.gz` | unpack, `./install.sh` (a user Flatpak, `studio.fnc.END.Editor`, GNOME 51 runtime), start "END Editor" |

Each package has a `README.txt` for players (`scripts/release/readme/`), `VERSION.txt` and the license. No package
holds game data: the game finds the player's own Zero Hour (`Core/GameEngine/Include/Common/GameDataLocator.h`):

- the folder of END itself, then on Windows the registry key the game's installers write (retail, The First
  Decade, Origin, the EA App, Steam's install script);
- every Steam library listed in `libraryfolders.vdf` (both of its formats), the app folder from
  `appmanifest_2732960.acf`: Steam on Windows (registry), `~/Library/Application Support/Steam`, `~/.steam`,
  `~/.local/share/Steam`, the Steam Flatpak and snap;
- `~/GeneralsX/GeneralsZH`;
- Steam for Windows in CrossOver or Whisky bottles (macOS) and in `~/.wine` (Linux).

`-assetPath`, `CNC_GENERALS_ZH_PATH` and `AssetPath` under `[Paths]` in an `Options.ini` next to END still choose
the folder. Otherwise (`Core/GameEngine/Include/Common/GameDataStartupFlow.h`) the game first takes the folder it
remembered, then the one it finds, and remembers that; with none it asks before the engine starts, in a system dialog
in English or Russian by the system's language: "Where is Zero Hour?" with "Choose folder..." (Enter) and "Quit"
(Esc), then the system's folder picker (NSOpenPanel, IFileOpenDialog, the desktop portal's FileChooser in the
Flatpak). The picked folder may be the game's folder, the one it is in or a Steam library; a folder without the
game's archives is named with what it lacks and the question comes again. When the remembered folder lost its files
the dialog says "Can't find the Zero Hour files in <path>. Show where they are." The folder is remembered in
`Settings.ini` (`[GameData]`, `ZeroHourPath=`, written atomically) in `~/Library/Application Support/END/`,
`%APPDATA%\END\` or `$XDG_CONFIG_HOME/END/` (the Flatpak's `~/.var/app/studio.fnc.END/config/END/`), which outlive
reinstalling END. Quit, and a headless run without data, exit with code 3. There is no separate helper for the
data: the game is the one entry point on every system.

The editor packages hold no game data either. A first start of the editor opens the folder it used last, else the
one END remembers in its `Settings.ini` (above: a player who started END once needs nothing more; in the editor's
Flatpak read only from the END Flatpak's and the native game's config folders), else Windows' installer registry
key, `~/GeneralsX/GeneralsZH` or Steam's libraries (Windows and Linux); with none it asks "Where is Zero Hour?" and
opens the folder picker. `--find-game` prints the folder a start would open (exit 3: none). The base game's archives
(most models) are found inside Zero Hour (Steam's `ZH_Generals`, as the game takes them), next to it or in Steam, else chosen with Base Generals Folder. Play starts
`/Applications/END.app` on macOS, the END Flatpak on Linux; on Windows the player picks `END.exe` once in Play
Settings.

END's own archives (`generalsx.big`, `EndMaps.big`) stay in END's folder (`Contents/Resources` in END.app); the
engine mounts them over the game data. Nothing is written into the game's folder.

## The version

`end-version.txt` holds END's version (MAJOR.MINOR.PATCH). The game names its build `END 0.1.0 (<9 hex digits of
the commit>)`, with `~` before the commit when the build had uncommitted changes:

- in the main menu's bottom corner;
- first in the log (`[END] END 0.1.0 (...)`);
- in every save: the game state block is version 3 and ends with this text (`SaveGameInfo::endVersion`). Saves of
  builds before 0.1.0 (version 2) load as before, with an empty END version: later releases can migrate saves by it;
- in every replay: the header's build time text is followed by it (the header's format is EA's, unchanged).

Raise the version in `end-version.txt` before a release; the packages' file names and README take it from there.

## Saves of past releases (the save corpus)

Every build must load the saves of the past releases, the owner's own among them (a main rule of the project, the
owner on 30/12/2026). `scripts/qa/saves/save_corpus.py` keeps a corpus of saves on casablanca, in
`/mnt/data/ci/woodpecker/work/save-corpus` (`/ci/save-corpus` in Woodpecker's steps; never in the repository: a save
holds its map, EA's among them; copies only, the owner's files are never changed): the owner's saves from the gaming
PC and the Mac with the user maps of that machine, and a save of each release (`release-vX.Y.Z-<map>`, made by that
release's build on Tournament Desert and on Straight to Hormuz). `check` loads each one with a build headless and
writes a table: loaded or the player's message, the logic CRC after the load against the CRC its own build loads it
with (where the corpus knows it), the game played on 900 frames. A save of another game (a newer game state version,
or one not written by END) passes when it is refused without a crash and with a message to the player. A failure found
and not fixed yet is marked with its card (`knownFailure` in the save's json): red in the table, not counted by the
exit code.

```bash
S=scripts/qa/saves/save_corpus.py C=/mnt/data/ci/woodpecker/work/save-corpus
IMAGE=generalsx/linux-builder:latest   # the CI's image: the builds need its libraries
# new saves of the owner (copies, fetched as the replay stand fetches replays), with that machine's user maps
python3 -I $S --corpus $C add pc <copies>/*.sav --maps /mnt/data/ci/replay-stand/maps/pc --origin "gaming-pc:<Save folder>"
# after a release: its saves, made by its build (the replay stand builds a commit: replay_stand.py build vX.Y.Z)
python3 -I $S --corpus $C --docker $IMAGE make /mnt/data/ci/replay-stand/builds/<commit>/END vX.Y.Z --commit <commit>
# the load CRC of the owner's saves a kept build made (the header's commit is the build's)
python3 -I $S --corpus $C --docker $IMAGE reference /mnt/data/ci/replay-stand/builds/<commit>/END --commit <commit>
# a build: the table (reports/<time>.md), exit code = failed saves
python3 -I $S --corpus $C --docker $IMAGE check <END binary>
```

Saves with the same CRC later in the game (the "Кадр дальше" column) are not required: the simulation changes
between builds on purpose, as with replays; the CRC right after the load must be the same.

## The changelog

Before a release is published (`website/publish.sh`), its entry goes on top of the changelog page, in English and in
Russian: `website/src/changelog/index.html` and `website/src/ru/changelog/index.html` (endrts.com/changelog/), as
`END <version>` with the release date and a "Commits of <version>" link that compares the previous release's commit
with this one. These are release notes for players and mappers, not a list of commits.
Each release also gets a page of its own, endrts.com/changelog/<version>/ (and /ru/changelog/<version>/), which
`build_site.py` makes from the same section: write the entry once, on the list.

- Built from the commits since the previous release (`git log <previous>..<this>`, the merges and the diary), grouped
  into New, Online, Engine (new engine abilities and engine fixes), Editor, Platforms and Fixes. Only what a player,
  or a mapper in the END Editor, sees or uses: no server-side or internal changes, tooling, tests, CI or refactors;
  tiny items merged into one line.
- One short line per item in plain words, the way a player or a modder sees it: no commit hashes, no internal names.
- Only a short hyphen, never a long dash (`build_site.py` refuses a page with one); nothing about future plans;
  no private names or addresses.
- Notes of the next release can be written before it is out: they wait at the top of both pages between a line
  `<!-- unreleased` and a line `-->` (only `<h3>` and `<ul>`, no `<section>`). `build_site.py` leaves such a block out
  of the site (after its checks, so a long dash there stops the build too). At the release, move them into the new
  `END <version>` section and leave an empty block, or none.

## The update check (latest.json)

The game asks endrts.com whether a newer END is out (the engine's `Core/GameEngine/Include/Common/UpdateCheck.h`):
the first time the main menu opens it downloads `https://endrts.com/download/latest.json` in the background (5 s to
connect, 10 s at most, nothing waits for it; offline or any error: only an `UPDATE_CHECK state=failed` line in the
log). When that version is newer than the running one (Semantic Versioning), the main menu shows "END <version> is
available - download" over the version in its corner; a click opens the file's `url` in the browser. Nothing is
installed. The request's User-Agent is `END/<version> (<system>; <architecture>)`, e.g. `END/0.1.4 (macOS; arm64)`;
the site's log keeps only that, no address, and the end-server's `tools/site_counts.py` counts the checks by version
and system ("Version checks": one per game start, not people).

`website/build_site.py` writes the file on every build, for the `--version` the site is built for, so publishing a
release updates it:

```json
{"version": "0.1.4", "url": "https://endrts.com/download/", "commit": "48c101a16", "date": "2026-12-15"}
```

`commit` (the last commit of the release's "Commits of" link) and `date` come from the version's changelog section;
a version without one gets only `version` and `url`. The game needs `version` and an https `url` and ignores other
fields, so later sites may add some.

Off with `UpdateCheck = no` in `Options.ini` or `-noUpdateCheck`. It does not run in headless games or in test runs
(`-testMap`, `-lanTest`, `-campaignTest`, replays given on the command line, `-shellClicks`), so tests and CI never go
to the network, nor in builds with uncommitted changes or debug builds unless `-updateCheckDevBuild`.
`-updateCheckUrl <url>` reads another file: a `file://` path is read from the disk (`scripts/qa/menus/run-update-notice-checks-macos.sh`
checks the line with a fake latest.json that way). The check is UI only: nothing of it reaches the game logic, the
CRCs or replays.

## The official maps

`scripts/release/build-end-maps.sh <end-editor-cli> <EndMaps.big>` makes every official END map from nothing
with the END Editor's agent commands and this machine's game data, and packs them as `Maps\<name>\<name>.endmap`.
The game lists END map files of its archives among the official maps (`MapCache::loadEndMapsFromArchives`). Today:
"Straight to Hormuz" (`scripts/qa/maps/hormuz/build_hormuz_map.py`; on 08/12/2026 the build gave the owner's file of
07/12/2026 byte for byte), "Bay of Pigs" (6 players, `scripts/qa/maps/bay_of_pigs/build_bay_of_pigs_map.py`, from
nothing as Hormuz; a user map before 0.1.6; test: `scripts/qa/maps/run-bay-of-pigs-map-tests-macos.sh`) and the community map "Pripyat V3" by belzebubukas (not made from nothing: the author's map,
kept in `scripts/qa/maps/pripyat/` and saved as an END map by `build_pripyat_map.py`; credit and permission in
`CREDITS.md`; test: `scripts/qa/maps/run-pripyat-map-tests-macos.sh`).

## Building the packages

GitHub Actions, workflow **END Release Packages** (`.github/workflows/end-release-packages.yml`), started by hand
with the commit to package. It builds:

1. `EndMaps.big` on the gaming PC (game data; end-editor-cli x64);
2. Windows on GitHub's Windows runner (MSVC x86), signed by SignPath (below);
3. the END Editor for Windows on GitHub's Windows runner (`Editor/windows/build.ps1 -SkipTests`: the core with MSVC
   x64, the WPF client published self-contained), `END-Editor-<v>-windows-x64.zip`, unsigned (SignPath signs END.exe
   only; signing the editor too needs `END Editor.exe` in `.signpath/artifact-configuration.xml` and its own version
   check);
4. `SHA256SUMS.txt`, and one artifact `END-<v>-packages` with the packages and the sums.

Since 11/12/2026 GitHub Actions runs no Linux or macOS job, so this workflow makes the Windows package only. The macOS
and Linux packages are made by hand with the commands below (on the Mac with the Developer ID, on Linux with
flatpak-builder) until END's own CI (Woodpecker) gets a release pipeline; Woodpecker's macos workflow checks the macOS
package on every push to master or dev (`release-package-check`, signed ad hoc).

The input "Only build the Windows game and editor, unsigned" runs the two Windows builds alone (the editor's package
is kept as the artifact `package-editor-windows`), a check that they build.

`package_release.py check <package>` opens a package and checks it (the version, the map, the README; on Windows
the UTF-8 code page manifest of `END.exe`, its version resource and that no EA DLL is in it). On macOS
`scripts/qa/release/run-release-check-macos.sh <END.app> [old app]` plays the packaged game headless as a player
starts it: no data (exit 3), data in a CrossOver bottle, the version, Hormuz as an official map, a save with the
version, and an old build's save loading with the same CRCs.

By hand, on one machine:

```bash
./scripts/release/build-end-maps.sh build/editor-core/end-editor-cli release-input/EndMaps.big
GX_BUNDLE_APP_OUTPUT=/tmp/app/GeneralsXZH.app ./scripts/build/macos/bundle-macos-zh.sh
python3 scripts/release/package_release.py macos --app /tmp/app/GeneralsXZH.app --end-maps release-input/EndMaps.big --out dist
# the END Editor (macOS: on the Mac with the Developer ID; Linux: with flatpak-builder and the GNOME 51 SDK)
CMAKE_BUILD_PARALLEL_LEVEL=4 ./Editor/macos/build.sh
python3 scripts/release/package_release.py editor-macos --app "build/editor-macos/END Editor.app" --out dist
FLATPAK_JOBS=4 ./scripts/build/linux/build-editor-flatpak.sh build/linux-x86_64-END-Editor.flatpak
python3 scripts/release/package_release.py editor-linux --flatpak build/linux-x86_64-END-Editor.flatpak --out dist
# the one download of Windows and Linux: the game and the editor (the editor-windows package) side by side
python3 scripts/release/package_release.py windows --game <the Windows runtime folder> --end-maps release-input/EndMaps.big --editor-package dist/END-Editor-<v>-windows-x64.zip --out dist
./scripts/build/linux/build-linux-flatpak.sh linux64-deploy END     # with release-input/EndMaps.big in place
python3 scripts/release/package_release.py linux --flatpak build/linux-x86_64-END.flatpak --editor-flatpak build/linux-x86_64-END-Editor.flatpak --out dist
python3 scripts/release/package_release.py sums dist
```

The Windows editor package comes from the workflow's `package-editor-windows` artifact (or by hand on Windows:
`Editor\windows\build.ps1 -SkipTests -Out <folder>`, then `package_release.py editor-windows --editor <folder> --out
dist`; not a folder named `editor` in the checkout: Windows takes it for `Editor`, the sources). Put every package of the version into one `dist` before `sums`: `website/publish.sh --release dist` puts the
editor's next to the game's in `download/files/` and the editor pages offer them.

Checks of the editor packages beyond `package_release.py check` (each starts the packaged editor and opens a map):

- Windows: unzip, `"END Editor.exe" --find-game`, then `"END Editor.exe" --map-snapshot <zh> <base> <map> out.png`
  (works in an SSH session: Direct3D falls back to WARP);
- macOS (in the gui-sandbox VM, not on a desktop in use): the app copied out of the mounted disk image,
  `spctl --assess --type execute`, `"END Editor.app/Contents/MacOS/END Editor" --find-game` and `--map-snapshot`;
- Linux: install the bundle in a clean container, `flatpak run studio.fnc.END.Editor --find-game` with the data in a
  Steam library or behind an END `Settings.ini`, and `--screenshot <zh> <base> <map> out.png` (or `--ui-check`) under
  Xvfb.

Woodpecker's macos workflow packages the editor of every push to master or dev as well (`editor-package-check`, signed ad
hoc, not started).

## Apple signing

`package_release.py macos` signs `END.app` with the Developer ID Application certificate of team `QDTPG5DB79`
(hardened runtime, secure timestamp, every Mach-O inside first), sends it to Apple's notary service, staples the ticket
and checks it with `spctl`. The certificate and its private key, and the notarytool profile `end-notary` (an App Store
Connect API key), are in the login keychain of mac-laptop; nothing of them is in the repository or the workflow. The
only entitlement is `com.apple.security.cs.allow-dyld-environment-variables` on `END`: `run.sh` gives it its
libraries and SagePatch through `DYLD_*` variables. On a Mac without the certificate the app is signed ad hoc as
before and its README says how to allow it (`END_SIGNING=adhoc` forces that, `END_NOTARIZE=0` signs without
notarizing). `package_release.py editor-macos` signs `END Editor.app` the same way but without any entitlement (the
editor loads nothing through `DYLD_*`), then its disk image; `package_release.py macos-sign <app>` signs and
notarizes another bundle in place.
The package is a disk image (`make_dmg`, with dmgbuild from PyPI, pinned by hash in a virtual environment under
`~/Library/Caches/END/release-tools`): a Finder window of 640 x 480 with END.app, an arrow to a link to /Applications
and README.txt. Its window layout (.DS_Store) and the arrow background are made without
Finder. The disk image is signed with the Developer ID too, notarized and stapled; `package_release.py check` mounts it
and checks it like the other packages (with the macOS 14 check over every Mach-O in it).

## Windows signing (SignPath)

`END.exe` is signed with Authenticode by [SignPath Foundation](https://signpath.org) through
[SignPath.io](https://about.signpath.io), free for open source projects (applied for in December 2026; the policy the
players see is https://endrts.com/code-signing/). Their rules shape the workflow:

- the exe is built from the commit on GitHub-hosted runners only, without caches; every job before the signing
  request runs on a GitHub-hosted runner (`maps` on casablanca and `macos` on mac-laptop wait for it);
- only END's own program is signed, `END.exe`, and only when its version resource says ProductName `END`
  and ProductVersion `end-version.txt` (`resources/endversion/endversion.rc.in`, checked by the workflow and by
  `package_release.py check`). The third-party DLLs stay as their projects ship them;
- every signing request is approved by hand in SignPath (approver: fnc12), for a run started on `master` or a tag
  with an empty "ref" input (SignPath checks the run's own commit).

Jobs: `windows-build` uploads the runtime folder as `windows-game-unsigned`; `windows-sign` sends it to SignPath with
`signpath/github-action-submit-signing-request`, waits up to about 5 hours for the approval and uploads
`windows-game-signed`; `windows` checks the signature (`Get-AuthenticodeSignature`) and packages it.
`windows-sign` runs only when the repository variable `SIGNPATH_ORGANIZATION_ID` is set; until then the package is
unsigned with a warning.

Once SignPath accepts the project, in SignPath:

1. project `END`, repository https://github.com/fnc12/END, trusted build system "GitHub.com" linked to it, and the
   SignPath GitHub App installed on `fnc12/END`;
2. artifact configuration `windows-game` from `.signpath/artifact-configuration.xml` (pasted; set as default);
3. signing policy `release-signing` with the SignPath Foundation certificate, approver fnc12, origin verification on,
   allowed branches `master` and tags;
4. a CI user with submitter rights on that policy, its API token.

And in GitHub (Settings, Secrets and variables, Actions): the secret `SIGNPATH_API_TOKEN`, the variable
`SIGNPATH_ORGANIZATION_ID`, and only when the names differ from the above `SIGNPATH_PROJECT_SLUG`,
`SIGNPATH_SIGNING_POLICY_SLUG`, `SIGNPATH_ARTIFACT_CONFIGURATION_SLUG`.

## Not decided yet

- Where the downloads are hosted.
