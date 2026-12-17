/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

#include "Lib/BaseType.h"
#include "Common/GameType.h"
#include "GameLogic/Pathfinder/PathfindConstants.h"

#include <array>

class PathfindServicesInterface;
class Xfer;

// END @refactor fnc12 17/12/2026 The pathfinder's queue of path requests: the objects waiting for their path, served
// a frame's budget of cells at a time, moved out of Pathfinder (AIPathfind.cpp) as it was. Pathfinder::crc and
// Pathfinder::xfer write its fields where they always were; it writes no version of its own.
class PathfindRequestQueue {
  public:
    PathfindRequestQueue(PathfindServicesInterface& pathfindServices, Int& m_cumulativeCellsAllocated);

    void reset();

    Bool queueForPath(ObjectID id);  ///< The object wants to request a pathfind, so put it on the list to process.
    void processPathfindQueue();  ///< Process some or all of the queued pathfinds.

    void crcRequests(Xfer* xfer);
    void xferRequests(Xfer* xfer);

    Bool isQueueFromSave() const;

  private:
    PathfindServicesInterface& pathfindServices;
    Int& m_cumulativeCellsAllocated;

    // Pathfind queue
    std::array<ObjectID, PATHFIND_QUEUE_LEN> m_queuedPathfindRequests;
    Int m_queuePRHead;
    Int m_queuePRTail;
    Bool queueFromSave;  ///< the queue of path requests came from a loaded save (Pathfinder::xfer version 2)
};
