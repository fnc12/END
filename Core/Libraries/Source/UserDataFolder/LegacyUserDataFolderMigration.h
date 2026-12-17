/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// GeneralsX @bugfix fnc12 07/12/2026 Windows: the user data folder that builds before the UTF-8 code page
// used (docs/WORKDIR/planning/WINDOWS-UTF8-PATHS.md). The engine has always made the folder's path as UTF-8
// (AsciiString::translate of SHGetKnownFolderPath's answer), and those builds handed it to the narrow file
// functions, which read it in the system's ANSI code page: a Documents folder with a Cyrillic name (OneDrive in
// Russian) became a folder of other letters next to it (each Cyrillic letter's two UTF-8 bytes read as two
// letters of code page 1251), and the saves, Options.ini, replays and maps went there. Now the game runs
// with the UTF-8 code page (GeneralsMD/Code/Main/app.manifest) and uses the real folder; this copies what the old folder holds and the real one lacks. It never deletes or replaces
// a file: the old folder stays as it was, with a note saying where its files went.

#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string_view>

class LegacyUserDataFolderMigration {
  public:
    // The name of the note left in the old folder once its files are copied; a folder with it is done.
    static constexpr std::wstring_view noteFileName = L"END - files copied to the new folder.txt";

    // The folder the old builds used for the user data folder userDataFolder (UTF-8): its bytes read in
    // codePage, as CreateDirectoryA and fopen read them. Nothing when that is the same folder.
    std::optional<std::filesystem::path> legacyFolder(std::string_view userDataFolder, unsigned int codePage) const;

    // The system's ANSI code page, the one the old builds ran in (GetACP answers UTF-8 in this process).
    unsigned int systemAnsiCodePage() const;

    // Copies every file of legacyFolder that userDataFolder does not have, folders included; an existing
    // file is never replaced. When every file is there, the note is written into legacyFolder and the
    // number of files copied is returned; after an error nothing (the next start tries again).
    std::optional<std::size_t> migrate(const std::filesystem::path& legacyFolder,
                                       const std::filesystem::path& userDataFolder) const;

    // The game's start: the legacy folder of userDataFolder (UTF-8) in the system's code page, migrated
    // once. Does nothing when the process does not run with the UTF-8 code page (Windows before 10 1903,
    // which ignores the manifest: the game still uses the old folder there).
    void run(std::string_view userDataFolder) const;

  private:
    std::filesystem::path pathFromUtf8(std::string_view text) const;

    std::filesystem::path pathFromCodePage(std::string_view bytes, unsigned int codePage) const;

    bool writeNote(const std::filesystem::path& legacyFolder, const std::filesystem::path& userDataFolder) const;
};
