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

// GeneralsX @feature fnc12 08/12/2026 The system as GameDataLocator sees it (Common/GameDataSystem.h): the process
// environment, the registry on Windows (none elsewhere), files and folders through std::filesystem.

#pragma once

#include "Common/GameDataSystem.h"

class HostGameDataSystem : public GameDataSystem {
  public:
    std::optional<std::string> environmentVariable(std::string_view name) const override;
    std::optional<std::string> currentUserRegistryText(std::string_view keyPath,
                                                       std::string_view valueName) const override;
    std::optional<std::string> localMachineRegistryText(std::string_view keyPath,
                                                        std::string_view valueName) const override;
    bool fileExists(std::string_view path) const override;
    std::optional<std::string> readTextFile(std::string_view path) const override;
    std::vector<std::string> subdirectories(std::string_view path) const override;
    std::string executableDirectory() const override;
    bool writeTextFile(std::string_view path, std::string_view text) const override;
};
