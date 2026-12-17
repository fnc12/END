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

// GeneralsX @feature fnc12 10/12/2026 Where the player's Zero Hour is, remembered between starts in a small file of
// END's own, outside the app so it outlives reinstalling END:
// - macOS: ~/Library/Application Support/END/Settings.ini
// - Windows: %APPDATA%\END\Settings.ini
// - Linux: $XDG_CONFIG_HOME/END/Settings.ini, else ~/.config/END/Settings.ini (the Flatpak sets XDG_CONFIG_HOME to
//   ~/.var/app/studio.fnc.END/config, which "flatpak uninstall" keeps unless --delete-data is given).
// The file:
//   [GameData]
//   ZeroHourPath=/Users/me/Games/Zero Hour
// Other lines in it are kept when the path is written. Standalone: Tests/Catch2/game_data_startup_tests.cpp.

#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "Common/GameDataPlatform.h"
#include "Common/GameDataSystem.h"

class GameDataSettings {
  public:
    GameDataSettings(const GameDataSystem& gameDataSystem, GameDataPlatform gameDataPlatform);

    // The file above; empty when the system names no home folder.
    std::string filePath() const;

    // The path remembered in the file; nullopt when there is no file or no path in it.
    std::optional<std::string> rememberedZeroHourPath() const;

    // Writes the path into the file (atomically); false when it could not.
    bool rememberZeroHourPath(std::string_view zeroHourPath) const;

    // ZeroHourPath of the [GameData] section of the file's text.
    std::optional<std::string> zeroHourPathInText(std::string_view settingsText) const;

    // The file's text with ZeroHourPath set to the path (added when missing), every other line as it was.
    std::string textWithZeroHourPath(std::string_view settingsText, std::string_view zeroHourPath) const;

  private:
    const GameDataSystem& gameDataSystem;
    GameDataPlatform gameDataPlatform;
};
