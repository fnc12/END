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

// GeneralsX @feature fnc12 10/12/2026 What GameDataFolderCheck made of a folder the player picked: the Zero Hour folder
// in it (the folder itself, one inside it or the one it is in) and the game's files that folder lacks (none: it is
// Zero Hour's data).

#pragma once

#include <string>
#include <vector>

struct GameDataFolderChoice {
    std::string zeroHourPath;
    std::vector<std::string> missingFiles;

    bool holdsZeroHourData() const {
        return !this->zeroHourPath.empty() && this->missingFiles.empty();
    }
};
