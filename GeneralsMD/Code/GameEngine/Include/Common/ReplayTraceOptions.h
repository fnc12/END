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

#include "Common/AsciiString.h"

// GeneralsX @feature fnc12 03/12/2026 What -replayTrace and its companion options ask for
// (GameLogic/ReplayTrace.h): set on the command line, read when a replay starts playing back.
struct ReplayTraceOptions {
    // The trace file (-replayTrace <file>); empty: no trace.
    AsciiString file;

    // -replayTraceMoney <frames>: a "money" row per player whose money moved, every this many logic frames.
    UnsignedInt moneyFrames = 900;

    // -replayTracePositions <frames>: the positions of the objects that moved, every this many logic
    // frames (0: never).
    UnsignedInt positionFrames = 0;

    // -replayTraceTerrain <size>: the ground height of the map on a grid of this many world units
    // (0: no terrain rows).
    Int terrainCellSize = 0;

    // -replayTraceAll: projectiles (KindOf PROJECTILE) are traced as well.
    Bool allObjects = FALSE;
};
