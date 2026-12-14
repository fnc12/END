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

#include <string>

/// One path request the pathfinder's queue served in a slow logic frame (-logicProfile).
struct LogicFramePathRequest {
    std::string objectName;

    unsigned int objectID = 0;

    int playerIndex = -1;

    double milliseconds = 0.0;

    int cells = 0;

    /// Where the object was and where it asked to go (world units).
    float fromX = 0.0f;

    float fromY = 0.0f;

    float goalX = 0.0f;

    float goalY = 0.0f;

    /// Where the path it got ends, if it got one.
    bool foundPath = false;

    float pathEndX = 0.0f;

    float pathEndY = 0.0f;
};
