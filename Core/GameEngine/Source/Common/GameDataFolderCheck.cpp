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

// GeneralsX @feature fnc12 10/12/2026 Whether a folder is Zero Hour's data (Common/GameDataFolderCheck.h).

#include "Common/GameDataFolderCheck.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <optional>

#include "Common/GameDataLocator.h"
#include "Common/GameDataPathText.h"
#include "Common/GameDataPlatform.h"

namespace {
    constexpr std::array<std::string_view, 6> requiredArchives{"INIZH.big",
                                                               "W3DZH.big",
                                                               "TexturesZH.big",
                                                               "TerrainZH.big",
                                                               "WindowZH.big",
                                                               "MapsZH.big"};

    std::string lowerCase(std::string_view text) {
        std::string result(text);
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
        return result;
    }
}

GameDataFolderCheck::GameDataFolderCheck(const GameDataSystem& gameDataSystem) : gameDataSystem(gameDataSystem) {}

bool GameDataFolderCheck::hasFile(std::string_view folder, std::string_view name) const {
    // Linux tells the cases apart; installs copied from elsewhere may have the names in lower case.
    const GameDataPathText pathText;
    return this->gameDataSystem.fileExists(pathText.join(folder, name)) ||
           this->gameDataSystem.fileExists(pathText.join(folder, lowerCase(name)));
}

std::vector<std::string> GameDataFolderCheck::missingFiles(std::string_view folder) const {
    std::vector<std::string> missing;
    for (const std::string_view archive: requiredArchives) {
        if (folder.empty() || !this->hasFile(folder, archive)) {
            missing.emplace_back(archive);
        }
    }
    return missing;
}

GameDataFolderChoice GameDataFolderCheck::resolve(std::string_view pickedFolder) const {
    const GameDataPathText pathText;
    const std::string picked = pathText.withoutTrailingSeparator(pickedFolder);
    if (picked.empty()) {
        return GameDataFolderChoice{std::string(), this->missingFiles(std::string_view())};
    }

    std::vector<std::string> candidates;
    candidates.push_back(picked);
    std::vector<std::string> inside = this->gameDataSystem.subdirectories(picked);
    std::sort(inside.begin(), inside.end());
    candidates.insert(candidates.end(), inside.begin(), inside.end());
    // The platform does not matter here: steamZeroHourFolders reads only the Steam folder it is given.
    const GameDataLocator gameDataLocator(this->gameDataSystem, GameDataPlatform::linuxSystem);
    const std::string outside = pathText.parent(picked);
    // A Steam library or Steam itself, or its "steamapps" folder.
    const std::string steamRoot = lowerCase(pathText.name(picked)) == "steamapps" ? outside : picked;
    if (!steamRoot.empty()) {
        for (const std::string& steamFolder: gameDataLocator.steamZeroHourFolders(steamRoot, std::string_view())) {
            candidates.push_back(steamFolder);
        }
    }
    if (!outside.empty()) {
        candidates.push_back(outside);
    }

    std::optional<GameDataFolderChoice> partial;
    for (const std::string& candidate: candidates) {
        GameDataFolderChoice choice{candidate, this->missingFiles(candidate)};
        if (choice.holdsZeroHourData()) {
            return choice;
        }
        if (!partial && this->hasFile(candidate, requiredArchives.at(0))) {
            partial = std::move(choice);
        }
    }
    if (partial) {
        return *partial;
    }
    return GameDataFolderChoice{picked, this->missingFiles(picked)};
}
