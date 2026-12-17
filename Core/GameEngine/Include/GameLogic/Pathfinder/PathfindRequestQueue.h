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
    /// pathfindServicesInterface is what a served object's AI asks for its path (the pathfinder);
    /// cumulativeCellsAllocated is the pathfinder's count of the cells its searches examined, the frame's budget.
    PathfindRequestQueue(PathfindServicesInterface& pathfindServicesInterface, Int& cumulativeCellsAllocated);

    /// Empties the queue (a new map).
    void reset();

    /// The object wants to request a pathfind, so put it on the list to process. False if the queue is full.
    Bool queueForPath(ObjectID objectID);

    /// Serves the queued objects in order (each object's AI does its pathfind) until the queue is empty or this
    /// frame's searches examined PATHFIND_CELLS_PER_FRAME cells.
    void processPathfindQueue();

    /// The queue's part of Pathfinder::crc: the whole ring, its head and its tail.
    void crcRequests(Xfer& xfer);

    /// The queue's part of Pathfinder::xfer (version 2): the head and the queued objects in order.
    void xferRequests(Xfer& xfer);

    /// Whether the queue came from a loaded save.
    Bool isQueueFromSave() const;

  private:
    PathfindServicesInterface& pathfindServicesInterface;
    Int& cumulativeCellsAllocated;

    /// The ring of queued objects; the slots outside head..tail are INVALID_ID.
    std::array<ObjectID, PATHFIND_QUEUE_LEN> queuedObjectIDs{};
    /// The slot of the next object to serve.
    Int head = 0;
    /// The first free slot.
    Int tail = 0;
    /// The queue of path requests came from a loaded save (Pathfinder::xfer version 2).
    Bool queueFromSave = false;
};
