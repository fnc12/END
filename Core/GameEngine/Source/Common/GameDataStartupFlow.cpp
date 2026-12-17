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

// GeneralsX @feature fnc12 10/12/2026 Which Zero Hour folder the game starts with (Common/GameDataStartupFlow.h).

#include "Common/GameDataStartupFlow.h"

#include <cstdio>

#include "Common/GameDataFolderCheck.h"
#include "Common/GameDataLocator.h"
#include "Common/GameDataPathText.h"
#include "Common/GameDataPromptTexts.h"
#include "Common/GameDataSettings.h"

GameDataStartupFlow::GameDataStartupFlow(const GameDataSystem& gameDataSystem,
                                         GameDataPlatform gameDataPlatform,
                                         GameDataPrompt* gameDataPrompt) :
    gameDataSystem(gameDataSystem), gameDataPlatform(gameDataPlatform), gameDataPrompt(gameDataPrompt) {}

std::optional<GameDataLocation> GameDataStartupFlow::run() const {
    const GameDataSettings gameDataSettings(this->gameDataSystem, this->gameDataPlatform);
    const GameDataFolderCheck gameDataFolderCheck(this->gameDataSystem);
    const std::optional<std::string> rememberedPath = gameDataSettings.rememberedZeroHourPath();
    if (rememberedPath && gameDataFolderCheck.missingFiles(*rememberedPath).empty()) {
        return GameDataLocation{*rememberedPath, rememberedSource};
    }

    const GameDataLocator gameDataLocator(this->gameDataSystem, this->gameDataPlatform);
    if (std::optional<GameDataLocation> detected = gameDataLocator.locate()) {
        this->remember(detected->zeroHourPath);
        return detected;
    }
    return this->ask(rememberedPath);
}

std::optional<GameDataLocation> GameDataStartupFlow::ask(const std::optional<std::string>& rememberedPath) const {
    if (this->gameDataPrompt == nullptr) {
        return std::nullopt;
    }
    const GameDataPromptTexts texts(GameDataPromptTexts::isRussianLanguage(this->gameDataPrompt->systemLanguage()));
    const GameDataFolderCheck gameDataFolderCheck(this->gameDataSystem);
    const GameDataPathText pathText;
    // The picker opens where the remembered folder was, so a renamed or moved folder is near.
    std::string startFolder = rememberedPath ? pathText.parent(*rememberedPath) : std::string();
    GameDataQuestion question =
        rememberedPath ? texts.missingQuestion(*rememberedPath, startFolder) : texts.whereQuestion(startFolder);
    for (;;) {
        const std::optional<std::string> picked = this->gameDataPrompt->askForFolder(question);
        if (!picked) {
            return std::nullopt;
        }
        if (picked->empty()) {
            continue;
        }
        const GameDataFolderChoice choice = gameDataFolderCheck.resolve(*picked);
        if (choice.holdsZeroHourData()) {
            this->remember(choice.zeroHourPath);
            return GameDataLocation{choice.zeroHourPath, pickedSource};
        }
        startFolder = *picked;
        question = texts.invalidFolderQuestion(choice.zeroHourPath, choice.missingFiles, startFolder);
    }
}

void GameDataStartupFlow::remember(std::string_view zeroHourPath) const {
    const GameDataSettings gameDataSettings(this->gameDataSystem, this->gameDataPlatform);
    if (!gameDataSettings.rememberZeroHourPath(zeroHourPath)) {
        std::fprintf(stderr,
                     "[END] Could not remember the Zero Hour folder in %s\n",
                     gameDataSettings.filePath().c_str());
    }
}
