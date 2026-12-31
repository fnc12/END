/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#pragma once

#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include "time_compat.h"
#endif

// The replay of a match as far as it was recorded: the replay file's bytes (its header and the commands of the frames
// before now), when the match started and the map it is played on. A save holds it (SaveGameReplay), so a game loaded
// from the save is recorded on from it and its replay starts with the match, not with the load
// (RecorderClass::continueRecording).
struct MatchReplay {
    std::string bytes;
    SYSTEMTIME startTime = {};
    std::string mapPath;
};
