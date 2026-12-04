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

#pragma once

// GeneralsX @feature fnc12 04/12/2026 How a replay begins (Common/Recorder.h). A replay of a new game is EA's
// format, unchanged ("GENREP"). A replay of a game continued from a save ("GENSAV") holds the save file the
// game was loaded from: playback loads that save, then plays the commands recorded after it.
enum class ReplayStart
{
	NewGame,
	SaveGame
};
