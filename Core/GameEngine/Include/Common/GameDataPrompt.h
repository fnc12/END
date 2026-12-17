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

// GeneralsX @feature fnc12 10/12/2026 The system's dialog that asks the player where Zero Hour is, before the engine
// starts (GameDataStartupFlow): a message with "Choose folder..." (the default, Enter), "Open Steam page" when the
// question has a store page (opens it in the browser, the question stays) and "Quit" (Esc), then the system's folder
// picker. The game's are SdlGameDataPrompt (macOS, Linux) and WindowsGameDataPrompt
// (GeneralsMD/Code/Main); the unit tests answer with a fake one.

#pragma once

#include <optional>
#include <string>

#include "Common/GameDataQuestion.h"

class GameDataPrompt {
  public:
    virtual ~GameDataPrompt() = default;

    // The folder the player picked; an empty text when the player closed the picker without one (the question is
    // asked again); nullopt for Quit.
    virtual std::optional<std::string> askForFolder(const GameDataQuestion& gameDataQuestion) = 0;

    // The system's language for END's own words ("ru", "ru-RU", "en_US.UTF-8"); empty when unknown.
    virtual std::string systemLanguage() const = 0;
};
