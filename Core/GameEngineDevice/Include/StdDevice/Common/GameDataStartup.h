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

// GeneralsX @feature fnc12 08/12/2026 Before the engine starts: finds the player's Zero Hour data
// (Common/GameDataLocator.h) unless the player chose the folder, and hands it to the engine as CNC_GENERALS_ZH_PATH,
// the variable every part of the engine already reads (the archives, the loose files, the language). On macOS and
// Linux the game then runs in that folder, as its launchers did. Called by the platform's main().
// GeneralsX @feature fnc12 10/12/2026 The folder is remembered between starts, and when none is found the player is
// asked where it is (Common/GameDataStartupFlow.h).

#pragma once

#include <string_view>

class GameDataPrompt;

class GameDataStartup {
  public:
    // FALSE when the game has no Zero Hour data to start with: the player chose Quit in the dialog, or (without a
    // prompt, a headless run) none was found. assetPathArgument: the -assetPath argument, empty when none.
    // gameDataPrompt: the system's dialog, nullptr when nobody can be asked.
    bool prepare(std::string_view assetPathArgument, GameDataPrompt* gameDataPrompt) const;
};
