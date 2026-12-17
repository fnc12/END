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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Pathfinder/PathfindRequestQueue.h"

#include "Common/CRCDebug.h"
#include "Common/LogicFrameProfiler.h"
#include "Common/Player.h"
#include "Common/ThingTemplate.h"
#include "Common/Xfer.h"
#include "Common/XferCRC.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Object.h"

#define DEBUG_QPF

PathfindRequestQueue::PathfindRequestQueue(PathfindServicesInterface& pathfindServicesInterface,
                                           Int& cumulativeCellsAllocated) :
    pathfindServicesInterface(pathfindServicesInterface), cumulativeCellsAllocated(cumulativeCellsAllocated) {}

void PathfindRequestQueue::reset() {
    this->queuedObjectIDs.fill(INVALID_ID);
    this->head = 0;
    this->tail = 0;
    this->queueFromSave = false;
}

/**
 * Queues an object to do a pathfind.
 * It will call the object's ai update->doPathfind() during processPathfindQueue().
 */
Bool PathfindRequestQueue::queueForPath(ObjectID objectID) {
#ifdef DEBUG_LOGGING
    {
        Object* requestingObject = TheGameLogic->findObjectByID(objectID);
        if (requestingObject) {
            AIUpdateInterface* aiUpdateInterface = requestingObject->getAIUpdateInterface();
            if (aiUpdateInterface) {
                const Coord3D* requestedDestination = aiUpdateInterface->friend_getRequestedDestination();
                DEBUG_ASSERTLOG(requestedDestination->x != 0.0 && requestedDestination->y != 0.0,
                                ("Queueing pathfind to (0, 0), usually a bug. (Unit Name: '%s', Type: '%s')",
                                 requestingObject->getName().str(),
                                 requestingObject->getTemplate()->getName().str()));
            }
        }
    }
#endif

    /* Check & see if we are already queued. */
    Int slot = this->head;
    while (slot != this->tail) {
        if (this->queuedObjectIDs.at(slot) == objectID) {
            return true;
        }
        slot++;
        if (slot >= PATHFIND_QUEUE_LEN) {
            slot = 0;
        }
    }

    // Tail is the first available slot.
    Int nextSlot = this->tail + 1;
    if (nextSlot >= PATHFIND_QUEUE_LEN) {
        nextSlot = 0;
    }
    if (nextSlot == this->head) {
        DEBUG_CRASH(("Ran out of pathfind queue slots."));
        return false;
    }
    this->queuedObjectIDs.at(this->tail) = objectID;
    this->tail = nextSlot;
    return true;
}

/**
 * Process some path requests in the pathfind queue.
 */
void PathfindRequestQueue::processPathfindQueue() {
#ifdef DEBUG_QPF
#ifdef DEBUG_LOGGING
    Int startTimeMS = ::GetTickCount();
    __int64 startTime64;
    double timeToUpdate = 0.0f;
    __int64 endTime64;
    __int64 frequency64;
    QueryPerformanceFrequency((LARGE_INTEGER*)&frequency64);
    QueryPerformanceCounter((LARGE_INTEGER*)&startTime64);
#endif
#endif

    this->cumulativeCellsAllocated = 0;  // Number of pathfind cells examined.
    Int pathsFound = 0;
    while (this->cumulativeCellsAllocated < PATHFIND_CELLS_PER_FRAME && this->tail != this->head) {
        Object* object = TheGameLogic->findObjectByID(this->queuedObjectIDs.at(this->head));
        this->queuedObjectIDs.at(this->head) = INVALID_ID;
        if (object) {
            AIUpdateInterface* aiUpdateInterface = object->getAIUpdateInterface();
            if (aiUpdateInterface) {
                // END @feature fnc12 14/12/2026 -logicProfile: which requests a slow frame's path queue served.
                if (TheLogicFrameProfiler.isOn()) {
                    const std::chrono::steady_clock::time_point requestStart = TheLogicFrameProfiler.now();
                    const Int cellsBefore = this->cumulativeCellsAllocated;
                    LogicFramePathRequest pathRequest;
                    pathRequest.fromX = object->getPosition()->x;
                    pathRequest.fromY = object->getPosition()->y;
                    aiUpdateInterface->doPathfind(&this->pathfindServicesInterface);
                    if (const Coord3D* goal = aiUpdateInterface->getGoalPosition()) {
                        pathRequest.goalX = goal->x;
                        pathRequest.goalY = goal->y;
                    }
                    if (Path* path = aiUpdateInterface->getPath()) {
                        if (const PathNode* lastNode = path->getLastNode()) {
                            pathRequest.foundPath = true;
                            pathRequest.pathEndX = lastNode->getPosition()->x;
                            pathRequest.pathEndY = lastNode->getPosition()->y;
                        }
                    }
                    pathRequest.objectName = object->getTemplate()->getName().str();
                    pathRequest.objectID = static_cast<unsigned int>(object->getID());
                    if (const Player* controllingPlayer = object->getControllingPlayer()) {
                        pathRequest.playerIndex = controllingPlayer->getPlayerIndex();
                    } else {
                        pathRequest.playerIndex = -1;
                    }
                    pathRequest.milliseconds = TheLogicFrameProfiler.millisecondsSince(requestStart);
                    pathRequest.cells = this->cumulativeCellsAllocated - cellsBefore;
                    TheLogicFrameProfiler.addPathRequest(std::move(pathRequest));
                } else {
                    aiUpdateInterface->doPathfind(&this->pathfindServicesInterface);
                }
                pathsFound++;
            }
        }
        this->head = this->head + 1;
        if (this->head >= PATHFIND_QUEUE_LEN) {
            this->head = 0;
        }
    }
    if (pathsFound > 0) {
        PROFILER_PLOT("PathfindCells", static_cast<double>(this->cumulativeCellsAllocated));
        PROFILER_PLOT("PathfindPaths", static_cast<double>(pathsFound));
    }
#ifdef DEBUG_QPF
    if (pathsFound > 0) {
#ifdef DEBUG_LOGGING
        QueryPerformanceCounter((LARGE_INTEGER*)&endTime64);
        timeToUpdate = static_cast<double>(endTime64 - startTime64) / static_cast<double>(frequency64);
        if (timeToUpdate > 0.01f) {
            DEBUG_LOG(("%d Pathfind queue: %d paths, %d cells --",
                       TheGameLogic->getFrame(),
                       pathsFound,
                       this->cumulativeCellsAllocated));
            DEBUG_LOG(("time %f (%f)", timeToUpdate, (::GetTickCount() - startTimeMS) / 1000.0f));
        }
#endif
    }
#endif
}

void PathfindRequestQueue::crcRequests(Xfer& xfer) {
    xfer.xferUser(this->queuedObjectIDs.data(), sizeof(ObjectID) * PATHFIND_QUEUE_LEN);
    CRCDEBUG_LOG(("m_queuedPathfindRequests: %8.8X", static_cast<XferCRC&>(xfer).getCRC()));
    xfer.xferInt(&this->head);
    CRCDEBUG_LOG(("m_queuePRHead: %8.8X", static_cast<XferCRC&>(xfer).getCRC()));
    xfer.xferInt(&this->tail);
    CRCDEBUG_LOG(("m_queuePRTail: %8.8X", static_cast<XferCRC&>(xfer).getCRC()));
}

// END @bugfix fnc12 04/12/2026 The queue of path requests: the objects waiting for a path, in the order
// processPathfindQueue serves them, and where the queue stands in its ring (the ring is part of the CRC). The
// slots outside the queue are always INVALID_ID (queueForPath fills them, processPathfindQueue clears them).
void PathfindRequestQueue::xferRequests(Xfer& xfer) {
    xfer.xferInt(&this->head);
    Int queuedCount = this->tail - this->head;
    if (queuedCount < 0) {
        queuedCount += PATHFIND_QUEUE_LEN;
    }
    xfer.xferInt(&queuedCount);
    if (this->head < 0 || this->head >= PATHFIND_QUEUE_LEN || queuedCount < 0 || queuedCount >= PATHFIND_QUEUE_LEN) {
        throw XFER_INVALID_PARAMETERS;
    }
    if (xfer.getXferMode() == XFER_LOAD) {
        this->queuedObjectIDs.fill(INVALID_ID);
    }
    Int slot = this->head;
    for (Int queuedIndex = 0; queuedIndex < queuedCount; ++queuedIndex) {
        xfer.xferObjectID(&this->queuedObjectIDs.at(slot));
        slot = (slot + 1) % PATHFIND_QUEUE_LEN;
    }
    this->tail = slot;
    if (xfer.getXferMode() == XFER_LOAD) {
        this->queueFromSave = true;
    }
}

Bool PathfindRequestQueue::isQueueFromSave() const {
    return this->queueFromSave;
}
