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

// GeneralsX @feature fnc12 10/12/2026 Which Zero Hour folder the game starts with, when the player did not name one
// (-assetPath, CNC_GENERALS_ZH_PATH, Options.ini: GameDataStartup checks those first):
// 1. the remembered folder (Common/GameDataSettings.h) when it still has the game's archives;
// 2. else the folder GameDataLocator finds (Steam, the registry, Wine bottles, ...), which is then remembered;
// 3. else the player is asked (Common/GameDataPrompt.h): "Where is Zero Hour?", or, when the remembered folder lost
//    its files, "Can't find the Zero Hour files in <path>". The picked folder is checked (Common/GameDataFolderCheck.h)
//    and, when it is not Zero Hour's, the player is told what it lacks and asked again. The folder is remembered.
// Without a prompt (a headless run) nobody is asked. Standalone: Tests/Catch2/game_data_startup_tests.cpp.

#pragma once

#include <optional>

#include "Common/GameDataLocation.h"
#include "Common/GameDataPlatform.h"
#include "Common/GameDataPrompt.h"
#include "Common/GameDataSystem.h"

class GameDataStartupFlow {
  public:
    // gameDataPrompt: nullptr when nobody can be asked.
    GameDataStartupFlow(const GameDataSystem& gameDataSystem,
                        GameDataPlatform gameDataPlatform,
                        GameDataPrompt* gameDataPrompt);

    // The Zero Hour folder to start with; nullopt when there is none (the player chose Quit, or nobody could be asked).
    std::optional<GameDataLocation> run() const;

    static constexpr const char* rememberedSource = "remembered";
    static constexpr const char* pickedSource = "picked by the player";

  private:
    std::optional<GameDataLocation> ask(const std::optional<std::string>& rememberedPath) const;

    void remember(std::string_view zeroHourPath) const;

    const GameDataSystem& gameDataSystem;
    GameDataPlatform gameDataPlatform;
    GameDataPrompt* gameDataPrompt;
};
