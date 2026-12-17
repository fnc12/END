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

PathfindRequestQueue::PathfindRequestQueue(PathfindServicesInterface& pathfindServices,
                                           Int& m_cumulativeCellsAllocated) :
    pathfindServices(pathfindServices), m_cumulativeCellsAllocated(m_cumulativeCellsAllocated) {}

void PathfindRequestQueue::reset() {
    for (m_queuePRHead = 0; m_queuePRHead < PATHFIND_QUEUE_LEN; m_queuePRHead++) {
        m_queuedPathfindRequests[m_queuePRHead] = INVALID_ID;
    }
    m_queuePRHead = 0;
    m_queuePRTail = 0;
    queueFromSave = false;
}

/**
 * Queues an object to do a pathfind.
 * It will call the object's ai update->doPathfind() during processPathfindQueue().
 */
Bool PathfindRequestQueue::queueForPath(ObjectID id) {
#ifdef DEBUG_LOGGING
    {
        Object* tmpObj = TheGameLogic->findObjectByID(id);
        if (tmpObj) {
            AIUpdateInterface* tmpAI = tmpObj->getAIUpdateInterface();
            if (tmpAI) {
                const Coord3D* pos = tmpAI->friend_getRequestedDestination();
                DEBUG_ASSERTLOG(pos->x != 0.0 && pos->y != 0.0,
                                ("Queueing pathfind to (0, 0), usually a bug. (Unit Name: '%s', Type: '%s')",
                                 tmpObj->getName().str(),
                                 tmpObj->getTemplate()->getName().str()));
            }
        }
    }
#endif

    /* Check & see if we are already queued. */
    Int slot = m_queuePRHead;
    while (slot != m_queuePRTail) {
        if (m_queuedPathfindRequests[slot] == id) {
            return true;
        }
        slot++;
        if (slot >= PATHFIND_QUEUE_LEN) {
            slot = 0;
        }
    }

    // Tail is the first available slot.
    Int nextSlot = m_queuePRTail + 1;
    if (nextSlot >= PATHFIND_QUEUE_LEN) {
        nextSlot = 0;
    }
    if (nextSlot == m_queuePRHead) {
        DEBUG_CRASH(("Ran out of pathfind queue slots."));
        return false;
    }
    m_queuedPathfindRequests[m_queuePRTail] = id;
    m_queuePRTail = nextSlot;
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
    __int64 endTime64, freq64;
    QueryPerformanceFrequency((LARGE_INTEGER*)&freq64);
    QueryPerformanceCounter((LARGE_INTEGER*)&startTime64);
#endif
#endif

    m_cumulativeCellsAllocated = 0;  // Number of pathfind cells examined.
    Int pathsFound = 0;
    while (m_cumulativeCellsAllocated < PATHFIND_CELLS_PER_FRAME && m_queuePRTail != m_queuePRHead) {
        Object* obj = TheGameLogic->findObjectByID(m_queuedPathfindRequests[m_queuePRHead]);
        m_queuedPathfindRequests[m_queuePRHead] = INVALID_ID;
        if (obj) {
            AIUpdateInterface* ai = obj->getAIUpdateInterface();
            if (ai) {
                // GeneralsX @feature fnc12 14/12/2026 -logicProfile: which requests a slow frame's path queue served.
                if (TheLogicFrameProfiler.isOn()) {
                    const std::chrono::steady_clock::time_point requestStart = TheLogicFrameProfiler.now();
                    const Int cellsBefore = m_cumulativeCellsAllocated;
                    LogicFramePathRequest pathRequest;
                    pathRequest.fromX = obj->getPosition()->x;
                    pathRequest.fromY = obj->getPosition()->y;
                    ai->doPathfind(&pathfindServices);
                    if (const Coord3D* goal = ai->getGoalPosition()) {
                        pathRequest.goalX = goal->x;
                        pathRequest.goalY = goal->y;
                    }
                    if (Path* path = ai->getPath()) {
                        if (const PathNode* lastNode = path->getLastNode()) {
                            pathRequest.foundPath = true;
                            pathRequest.pathEndX = lastNode->getPosition()->x;
                            pathRequest.pathEndY = lastNode->getPosition()->y;
                        }
                    }
                    pathRequest.objectName = obj->getTemplate()->getName().str();
                    pathRequest.objectID = static_cast<unsigned int>(obj->getID());
                    pathRequest.playerIndex =
                        obj->getControllingPlayer() ? obj->getControllingPlayer()->getPlayerIndex() : -1;
                    pathRequest.milliseconds = TheLogicFrameProfiler.millisecondsSince(requestStart);
                    pathRequest.cells = m_cumulativeCellsAllocated - cellsBefore;
                    TheLogicFrameProfiler.addPathRequest(std::move(pathRequest));
                } else {
                    ai->doPathfind(&pathfindServices);
                }
                pathsFound++;
            }
        }
        m_queuePRHead = m_queuePRHead + 1;
        if (m_queuePRHead >= PATHFIND_QUEUE_LEN) {
            m_queuePRHead = 0;
        }
    }
    if (pathsFound > 0) {
        PROFILER_PLOT("PathfindCells", (double)m_cumulativeCellsAllocated);
        PROFILER_PLOT("PathfindPaths", (double)pathsFound);
    }
#ifdef DEBUG_QPF
    if (pathsFound > 0) {
#ifdef DEBUG_LOGGING
        QueryPerformanceCounter((LARGE_INTEGER*)&endTime64);
        timeToUpdate = ((double)(endTime64 - startTime64) / (double)(freq64));
        if (timeToUpdate > 0.01f) {
            DEBUG_LOG(("%d Pathfind queue: %d paths, %d cells --",
                       TheGameLogic->getFrame(),
                       pathsFound,
                       m_cumulativeCellsAllocated));
            DEBUG_LOG(("time %f (%f)", timeToUpdate, (::GetTickCount() - startTimeMS) / 1000.0f));
        }
#endif
    }
#endif
}

void PathfindRequestQueue::crcRequests(Xfer* xfer) {
    xfer->xferUser(m_queuedPathfindRequests.data(), sizeof(ObjectID) * PATHFIND_QUEUE_LEN);
    CRCDEBUG_LOG(("m_queuedPathfindRequests: %8.8X", ((XferCRC*)xfer)->getCRC()));
    xfer->xferInt(&m_queuePRHead);
    CRCDEBUG_LOG(("m_queuePRHead: %8.8X", ((XferCRC*)xfer)->getCRC()));
    xfer->xferInt(&m_queuePRTail);
    CRCDEBUG_LOG(("m_queuePRTail: %8.8X", ((XferCRC*)xfer)->getCRC()));
}

// GeneralsX @bugfix fnc12 04/12/2026 The queue of path requests: the objects waiting for a path, in the order
// processPathfindQueue serves them, and where the queue stands in its ring (the ring is part of the CRC). The
// slots outside the queue are always INVALID_ID (queueForPath fills them, processPathfindQueue clears them).
void PathfindRequestQueue::xferRequests(Xfer* xfer) {
    xfer->xferInt(&m_queuePRHead);
    Int queuedCount = m_queuePRTail - m_queuePRHead;
    if (queuedCount < 0) {
        queuedCount += PATHFIND_QUEUE_LEN;
    }
    xfer->xferInt(&queuedCount);
    if (m_queuePRHead < 0 || m_queuePRHead >= PATHFIND_QUEUE_LEN || queuedCount < 0 ||
        queuedCount >= PATHFIND_QUEUE_LEN) {
        throw XFER_INVALID_PARAMETERS;
    }
    if (xfer->getXferMode() == XFER_LOAD) {
        for (ObjectID& request: m_queuedPathfindRequests) {
            request = INVALID_ID;
        }
    }
    Int slot = m_queuePRHead;
    for (Int i = 0; i < queuedCount; ++i) {
        xfer->xferObjectID(&m_queuedPathfindRequests.at(slot));
        slot = (slot + 1) % PATHFIND_QUEUE_LEN;
    }
    m_queuePRTail = slot;
    if (xfer->getXferMode() == XFER_LOAD) {
        queueFromSave = true;
    }
}

Bool PathfindRequestQueue::isQueueFromSave() const {
    return queueFromSave;
}
