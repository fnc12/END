# Windows: user data paths outside ASCII (UTF-8 code page)

Status: done 07/12/2026. The choice of the process code page (section 3) is **tentative**: it is the
recommendation, kept unless one of the risks in section 5 shows up; the alternatives are written down for
that case.

## 1. The bug

The owner's Documents folder is redirected to OneDrive with a Russian name, `C:\Users\fnc12\OneDrive\Документы`.
The game created and used `C:\Users\fnc12\OneDrive\Р”РѕРєСѓРјРµРЅС‚С‹` instead (UTF-16 code units 1056, 8221, 1056,
1109, ...: the UTF-8 bytes of "Документы" read as code page 1251). Maps put in the real
`Documents\Command and Conquer Generals Zero Hour Data\Maps` did not show in Skirmish, and saves, Options.ini and
replays went to the wrong folder. The END Editor (WPF, `Environment.SpecialFolder.MyDocuments`) used the real
folder, so the editor and the game disagreed about where user maps are. The same happens to any user data path
with letters outside the system's ANSI code page (a Cyrillic user name, a game installed under such a folder).

## 2. Cause

The engine's narrow strings are UTF-8: `GlobalData::BuildUserDataPathFromRegistry` takes the wide answer of
`SHGetKnownFolderPath(FOLDERID_Documents)` and converts it with `AsciiString::translate`, which writes UTF-8
(upstream PR #2528). Everything after that is narrow: `CreateDirectory` (A), `fopen`, `CreateFileA`,
`FindFirstFileA`, `std::filesystem::path` from `char`, `getenv`, the MiniDumper, Miles. On Windows the narrow
functions read their strings in the process's ANSI code page, which was the system's (1251 on a Russian system,
1252 on CI), not UTF-8. So the path the engine computed named another folder. SQLite takes UTF-8 file names on
every platform, so a narrow path also meant one thing to SQLite and another to the file functions.

## 3. The fix (recommended, tentative): the process runs with the UTF-8 code page

`GeneralsMD/Code/Main/app.manifest` says `<activeCodePage>UTF-8</activeCodePage>` (Windows 10 1903 and later).
Then `GetACP()` is 65001 in the game's process, and every narrow Win32 and CRT function, in our code and in
third-party DLLs, reads and returns UTF-8: the engine's UTF-8 strings are right everywhere without touching the
file layer. The END Editor already runs this way (`Editor/core/src/utf8.manifest`, the WPF `app.manifest`), so the
game and the editor now agree on folder names.

Why this and not the alternatives:

- **A. UTF-8 code page via the manifest (chosen).** One line, covers every narrow call (ours, EA's, the CRT's,
  Miles', DbgHelp's) at once, matches the editor, keeps the engine's AsciiString paths as they are on macOS,
  Linux and iOS (UTF-8 natively). Costs: needs Windows 10 1903+; text that the engine converts with `CP_ACP`
  now converts as UTF-8 (section 5).
- **B. UTF-8 inside, wide Win32 calls at the boundary.** Convert with `MultiByteToWideChar(CP_UTF8)` in every
  place the engine hands a path to Windows (`Win32LocalFileSystem`, `StdLocalFileSystem`, every `fopen`,
  `CreateDirectory`, `FindFirstFile`, `_access`, the MiniDumper, Miles' and Bink's file callbacks). Correct on old
  Windows too, but it is hundreds of call sites in EA code and third-party libraries we cannot change (Miles opens
  files by narrow name itself); one missed call is the same bug again. The alternative if A has to go.
- **C. Convert the Documents path to the ANSI code page** (`WideCharToMultiByte(CP_ACP)`). Works for "Документы" on
  a Russian system only; loses every letter the code page lacks (`?`), and the engine would then hold strings in two
  encodings (UTF-8 from `translate`, ANSI from the path). Rejected.

On Windows before 10 1903 the manifest entry is ignored: the game behaves as before (ASCII paths work, others
do not) and prints a warning (`[UserData] the process does not run with the UTF-8 code page`).

## 4. Migration of the old folder

`LegacyUserDataFolderMigration` (`Core/Libraries/Source/UserDataFolder`), called from
`BuildUserDataPathFromRegistry` (Documents only; `GENERALSX_USER_DATA_DIR` was never affected: the old builds
read the variable and used it in the same code page). On every start:

1. The old folder is the UTF-8 path read in the system's ANSI code page (`HKLM\...\Nls\CodePage\ACP`, what
   `CreateDirectoryA` did). The same name (ASCII path, or a system already on UTF-8): nothing to do.
2. If that folder exists and holds no note file, every file of it that the right folder does not have is copied
   there (folders included). An existing file is never replaced; nothing is deleted or moved.
3. When every file is there, the note `END - files copied to the new folder.txt` is written into the old folder
   (where its files went, that nothing was deleted, that the folder may be deleted after checking). A folder with
   the note is not looked at again, so a save the player deletes later does not come back. After an error no
   note is written and the next start tries again.

## 5. Risks of the UTF-8 code page, and what was checked

- **Logic and CRCs**: no logic reads the code page; the C runtime's locale stays "C" (no `setlocale`), so
  `tolower`/`isalpha` and the engine's byte-wise `toLower` are unchanged, and ASCII strings are the same bytes in
  every code page. The CI replay jobs (macOS, Linux, Windows) must stay equal.
- **Text input**: the game window is an ANSI window and `IMEManager` takes `WM_CHAR`'s wParam as a UTF-16 unit.
  For non-ASCII letters this was already wrong in code page 1251 (a Cyrillic letter showed as the Latin-1 letter
  of its byte); with UTF-8 it stays wrong in another way. ASCII typing is unchanged. Follow-up: make the game
  window a Unicode window (`RegisterClassW`, `DefWindowProcW`, the W message loop) so `WM_CHAR` is UTF-16, and drop
  `convertCharToWide`'s `CP_ACP` path. Not part of this fix.
- **`CP_ACP` conversions** (`IMEManager` only): the IME's MBCS fallback now reads UTF-8, which is what
  `ImmGetCompositionStringA` should return in this process (A functions convert with the process code page);
  it is only used when `ImmGetCompositionStringW` fails. Not checked with a real IME.
- **MinGW builds** do not compile `RTS.RC` (`GeneralsMD/Code/Main/CMakeLists.txt`), so they get no manifest; they
  are not a shipped target.

## 6. Tests

- `Tests/Catch2/user_data_path_tests.cpp` (CI: `unit-tests.yml`, Windows job): the test program embeds the game's
  own `app.manifest`, so it runs with the game's code page. It checks `GetACP() == 65001`; that a narrow UTF-8 path
  with Cyrillic and CJK letters made with `CreateDirectoryA`, written with `fopen`, opened with `CreateFileA`, as a
  narrow `std::filesystem::path`, opened by SQLite and read back through `getenv` names the same files as the wide
  path; the old folder's name for the owner's path in code page 1251 (the code units above); and the migration
  (copies only what is missing, replaces nothing, leaves the old files, writes the note once). Without the
  manifest entry the first two cases fail (CI's code page is 1252).
- `scripts/qa/replays/run-replay-tests-windows.ps1`: the throwaway user data folder's name has Cyrillic and CJK
  letters (no legacy code page holds both), so the Windows replay job plays the replays, the END test maps
  (`.endmap`), the saves and the save-start replays from such a folder. In a legacy code page the CJK letters
  of the folder's name become `?` in the narrow environment and arguments, so the game cannot find them there.

Checked before the push (07/12/2026; the gaming PC was in use and the Parallels licence has expired): the test
file built with MinGW-w64 (x64) and run under Wine 9 on casablanca: with the manifest 4 of 4 cases pass (36
assertions); the same program without the manifest gets code page 1252 and fails both path cases (the folder
made with `CreateDirectoryA` is not the wide one, SQLite cannot open the file: `SQLITE_CANTOPEN`). The MSVC build
and the game run on Windows in CI.

## 7. Found with it: cached user maps showed "MISSING: 'MAP:...'" in the skirmish list

Not a code page problem, and on every platform: `MapCache::addMap` looked a cached map's name label up in the
game's strings only (EA's code for official maps), so from the second start on a user map whose name is in its
own strings (an END map file, or an EA map's map.str) showed as `MISSING: '<label>'`; the first start, which reads
the map, showed the name. Both paths now use `MapCache::mapDisplayName` (the game's strings first, then the map's
own). `-testMap` prints the list's entry before it reads the map again (`TEST_MAP map_list_name`), and the Hormuz
test checks it on its second start (`scripts/qa/maps/run-hormuz-map-tests-macos.sh`, the macOS CI job). Checked
on macOS with the owner's Strait of Hormuz map in a throwaway profile, two starts each: before the fix the second
start's list entry was `MISSING: 'MAP:StraitOfHormuz' (4)`, after it `Strait of Hormuz (4)` both times.
