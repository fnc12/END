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

// GeneralsX @feature fnc12 08/12/2026 Finds the player's own Zero Hour data, so a player starts END without setting
// anything (the first player release, docs/HOWTO/END-RELEASE.md). The game data is never part of END.
//
// A folder is Zero Hour's data when it holds INIZH.big. The places, in this order:
// - the folder of END's executable (END unpacked into the game's folder);
// - Windows: the registry key the game's installers write (retail, The First Decade, Origin, the EA App, and Steam's
//   install script: HKLM\SOFTWARE\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour, InstallPath);
// - Steam (app 2732960): every Steam library of libraryfolders.vdf, the app's folder named by its
//   appmanifest_2732960.acf (installdir). Steam itself: the registry on Windows (SteamPath, InstallPath),
//   ~/Library/Application Support/Steam on macOS, ~/.steam/steam, ~/.steam/root, ~/.local/share/Steam, the Steam
//   Flatpak's and the Steam snap's folders on Linux;
// - the folder scripts/get-assets.sh downloads into (~/GeneralsX/GeneralsZH; macOS and Linux);
// - Steam for Windows inside Wine: CrossOver's and Whisky's bottles on macOS, ~/.wine on Linux (the library paths
//   in such a Steam are Windows paths: C: is the bottle's drive_c, other letters its dosdevices).
// Nothing is looked for when the player chose the folder: -assetPath, CNC_GENERALS_ZH_PATH (or the older
// GENERALSX_ASSET_PATH, CNC_ZH_INSTALLPATH), or AssetPath in the [Paths] of an Options.ini next to the executable.
// Standalone (no engine types): Tests/Catch2/game_data_locator_tests.cpp.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Common/GameDataLocation.h"
#include "Common/GameDataPlatform.h"
#include "Common/GameDataSystem.h"

class GameDataLocator {
  public:
    GameDataLocator(const GameDataSystem& gameDataSystem, GameDataPlatform gameDataPlatform);

    // Whether the player chose the data folder (see above); assetPathArgument: the -assetPath argument, empty when
    // none.
    bool isChosenByPlayer(std::string_view assetPathArgument) const;

    // Every place to look in, in order (also the ones without the data).
    std::vector<GameDataLocation> candidates() const;

    // The first candidate that holds Zero Hour's data; nullopt when none does.
    std::optional<GameDataLocation> locate() const;

    // Whether the folder holds Zero Hour's data (INIZH.big).
    bool holdsZeroHourData(std::string_view path) const;

    // The Zero Hour folders of the Steam installed at steamRoot (one per library that has the app). bottleRoot: the
    // Wine bottle that Steam runs in (its libraries are Windows paths), empty for a Steam of this system.
    std::vector<std::string> steamZeroHourFolders(std::string_view steamRoot, std::string_view bottleRoot) const;

    // A Windows path of a Wine bottle as a path of this system: "C:\Games\X" in /b is /b/drive_c/Games/X.
    std::string bottlePath(std::string_view bottleRoot, std::string_view windowsPath) const;

  private:
    void addSteamCandidates(std::vector<GameDataLocation>& gameDataLocations,
                            std::string_view steamRoot,
                            std::string_view bottleRoot,
                            std::string_view source) const;

    void addBottleCandidates(std::vector<GameDataLocation>& gameDataLocations,
                             std::string_view bottlesFolder,
                             std::string_view source) const;

    std::string homeDirectory() const;

    const GameDataSystem& gameDataSystem;
    GameDataPlatform gameDataPlatform;
};
