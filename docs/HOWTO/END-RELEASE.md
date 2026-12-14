# Making an END player release

How the player packages of END are made and what a player gets. Nothing here publishes anything: the workflow
keeps the packages as its run's artifacts, and where they go (a GitHub Release, a website) is decided separately.

## What a player gets

| OS | Download | Steps |
|----|----------|-------|
| Windows 10 1903+ / 11 | `END-<v>-windows-x86.zip` | unzip anywhere, double-click `END.exe` (until it is signed, SmartScreen: More info, Run anyway) |
| macOS 14+ (Sonoma), Apple Silicon | `END-<v>-macos-arm64.dmg` | open the disk image, drag `END.app` onto Applications; signed with END's Developer ID and notarized, macOS asks once "Open?" |
| Linux x86_64 | `END-<v>-linux-x86_64.tar.gz` | unpack, `./install.sh` (a user Flatpak), start "END" |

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

## The changelog

Before a release is published (`website/publish.sh`), its entry goes on top of the changelog page, in English and in
Russian: `website/src/changelog/index.html` and `website/src/ru/changelog/index.html` (endrts.com/changelog/), as
`END <version>` with the release date and a "Commits of <version>" link that compares the previous release's commit
with this one. These are release notes for players and mappers, not a list of commits.

- Built from the commits since the previous release (`git log <previous>..<this>`, the merges and the diary), grouped
  into New, Online, Engine (new engine abilities and engine fixes), Editor, Platforms and Fixes. Only what a player,
  or a mapper in the END Editor, sees or uses: no server-side or internal changes, tooling, tests, CI or refactors;
  tiny items merged into one line.
- One short line per item in plain words, the way a player or a modder sees it: no commit hashes, no internal names.
- Only a short hyphen, never a long dash (`build_site.py` refuses a page with one); nothing about future plans;
  no private names or addresses.

## The official maps

`scripts/release/build-end-maps.sh <end-editor-cli> <EndMaps.big>` makes every official END map from nothing
with the END Editor's agent commands and this machine's game data, and packs them as `Maps\<name>\<name>.endmap`.
The game lists END map files of its archives among the official maps (`MapCache::loadEndMapsFromArchives`). Today:
"Straight to Hormuz" (`scripts/qa/maps/hormuz/build_hormuz_map.py`; on 08/12/2026 the build gave the owner's file of
07/12/2026 byte for byte).

## Building the packages

GitHub Actions, workflow **END Release Packages** (`.github/workflows/end-release-packages.yml`), started by hand
with the commit to package. It builds:

1. `EndMaps.big` on the gaming PC (game data; end-editor-cli x64);
2. Windows on GitHub's Windows runner (MSVC x86), signed by SignPath (below);
3. `SHA256SUMS.txt`, and one artifact `END-<v>-packages` with the package and the sums.

Since 11/12/2026 GitHub Actions runs no Linux or macOS job, so this workflow makes the Windows package only. The macOS
and Linux packages are made by hand with the commands below (on the Mac with the Developer ID, on Linux with
flatpak-builder) until END's own CI (Woodpecker) gets a release pipeline; Woodpecker's macos workflow checks the macOS
package on every push to master (`release-package-check`, signed ad hoc).

The input "Only build the Windows game, unsigned" runs the Windows build alone, a check that it builds.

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
python3 scripts/release/package_release.py windows --game <the Windows runtime folder> --end-maps release-input/EndMaps.big --out dist
./scripts/build/linux/build-linux-flatpak.sh linux64-deploy END     # with release-input/EndMaps.big in place
python3 scripts/release/package_release.py linux --flatpak build/linux-x86_64-END.flatpak --out dist
python3 scripts/release/package_release.py sums dist
```

## Apple signing

`package_release.py macos` signs `END.app` with the Developer ID Application certificate of team `QDTPG5DB79`
(hardened runtime, secure timestamp, every Mach-O inside first), sends it to Apple's notary service, staples the ticket
and checks it with `spctl`. The certificate and its private key, and the notarytool profile `end-notary` (an App Store
Connect API key), are in the login keychain of mac-laptop; nothing of them is in the repository or the workflow. The
only entitlement is `com.apple.security.cs.allow-dyld-environment-variables` on `END`: `run.sh` gives it its
libraries and SagePatch through `DYLD_*` variables. On a Mac without the certificate the app is signed ad hoc as
before and its README says how to allow it (`END_SIGNING=adhoc` forces that, `END_NOTARIZE=0` signs without
notarizing). `package_release.py macos-sign <app>` signs and notarizes another bundle (the END Editor) the same way.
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
