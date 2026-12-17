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

// GeneralsX @feature fnc12 10/12/2026 The "Where is Zero Hour?" dialog on Windows (Common/GameDataPrompt.h): a task
// dialog with "Choose folder..." (the default, Enter), "Open Steam page" (opens the store page in the browser, the
// dialog stays open) and "Quit" (Esc), then the system's folder picker
// (IFileOpenDialog with FOS_PICKFOLDERS).

#pragma once

#include "Common/GameDataPrompt.h"

class WindowsGameDataPrompt : public GameDataPrompt {
  public:
    std::optional<std::string> askForFolder(const GameDataQuestion& gameDataQuestion) override;

    std::string systemLanguage() const override;

  private:
    // The folder picked; empty when the picker was closed without one or could not open.
    std::string pickFolder(const GameDataQuestion& gameDataQuestion) const;
};
