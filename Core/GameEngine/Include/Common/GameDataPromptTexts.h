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

// GeneralsX @feature fnc12 10/12/2026 The words of the "Where is Zero Hour?" dialog in English and Russian, chosen by
// the system's language: the dialog comes before the game's data, so EA's text (and its language) is not there yet.
// UTF-8 for the system's dialogs. No long dashes (the owner's rule for END's text). Standalone:
// Tests/Catch2/game_data_startup_tests.cpp.

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Common/GameDataQuestion.h"

class GameDataPromptTexts {
  public:
    explicit GameDataPromptTexts(bool useRussian);

    // "ru", "ru-RU", "ru_RU.UTF-8", "RU": Russian.
    static bool isRussianLanguage(std::string_view systemLanguage);

    // No Zero Hour found anywhere: what END needs and where to get it.
    GameDataQuestion whereQuestion(std::string_view startFolder) const;

    // The remembered folder no longer has the files.
    GameDataQuestion missingQuestion(std::string_view rememberedPath, std::string_view startFolder) const;

    // The picked folder is not Zero Hour's: what it lacks.
    GameDataQuestion invalidFolderQuestion(std::string_view pickedPath,
                                           const std::vector<std::string>& missingFiles,
                                           std::string_view startFolder) const;

    static constexpr std::string_view steamStorePage = "https://store.steampowered.com/app/2732960/";

  private:
    GameDataQuestion question(std::string message, std::string_view startFolder) const;

    std::string pick(std::wstring_view english, std::wstring_view russian) const;

    // UTF-8 of wide text (UTF-16 on Windows, UTF-32 elsewhere).
    std::string utf8(std::wstring_view text) const;

    bool russian;
};
