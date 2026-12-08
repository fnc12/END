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

#pragma once

#include <string>
#include <string_view>

class GameDataStartup
{
public:
	// FALSE when no Zero Hour data was found: the game cannot start, failureMessage() says why to the player.
	// assetPathArgument: the -assetPath argument, empty when none.
	bool prepare(std::string_view assetPathArgument) const;

	// What to tell the player when prepare() found nothing (plain text, for a message box).
	std::string failureMessage() const;
};
