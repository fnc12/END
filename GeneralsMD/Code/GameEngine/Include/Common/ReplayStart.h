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

// How a replay begins (Common/Recorder.h). A replay of a new game is EA's format ("GENREP"), or, on an END map,
// the same with the map file after the header ("GENMAP"), so it plays when the map was changed or deleted since. A
// replay of a game continued from a save of an older build ("GENSAV") holds the save file the game was loaded from:
// playback loads that save, then plays the commands recorded after it. A game loaded from a save of this build goes
// on with the match's replay the save holds (Common/SaveGameReplay.h).
enum class ReplayStart { NewGame, SaveGame };
