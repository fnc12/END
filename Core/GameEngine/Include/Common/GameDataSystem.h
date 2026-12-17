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

// GeneralsX @feature fnc12 08/12/2026 What GameDataLocator asks of the system: environment variables, the
// registry (Windows), files and folders. The game uses HostGameDataSystem (Core/GameEngineDevice); the unit tests
// a fake one with a made-up Steam install (Tests/Catch2/game_data_locator_tests.cpp). Paths are UTF-8 text with "/"
// or "\\" between folders.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

class GameDataSystem {
  public:
    virtual ~GameDataSystem() = default;

    // nullopt when the variable is not set or empty.
    virtual std::optional<std::string> environmentVariable(std::string_view name) const = 0;

    // A text value of a key under HKEY_CURRENT_USER or HKEY_LOCAL_MACHINE, as a 32-bit program reads it (the game
    // is one on Windows: HKLM\\SOFTWARE is the WOW6432Node view there); nullopt when missing or not on Windows.
    virtual std::optional<std::string> currentUserRegistryText(std::string_view keyPath,
                                                               std::string_view valueName) const = 0;
    virtual std::optional<std::string> localMachineRegistryText(std::string_view keyPath,
                                                                std::string_view valueName) const = 0;

    virtual bool fileExists(std::string_view path) const = 0;

    // The whole file; nullopt when it cannot be read.
    virtual std::optional<std::string> readTextFile(std::string_view path) const = 0;

    // The full paths of the folders right inside that folder (none when it does not exist).
    virtual std::vector<std::string> subdirectories(std::string_view path) const = 0;

    // The folder of the game's executable; empty when unknown.
    virtual std::string executableDirectory() const = 0;

    // GeneralsX @feature fnc12 10/12/2026 Writes the whole file atomically (a temporary file next to it, then renamed
    // over it, so a crash never leaves half a file), making its folders first; false when it could not.
    virtual bool writeTextFile(std::string_view path, std::string_view text) const = 0;
};
