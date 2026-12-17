#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "PathfindRequestQueueXfer.h"

#include "Common/XferCRC.h"
#include "Common/XferLoad.h"
#include "Common/XferSave.h"
#include "GameLogic/Pathfinder/PathfindRequestQueue.h"

#include "TemporaryFile.h"

PathfindRequestQueueXfer::PathfindRequestQueueXfer(PathfindRequestQueue& pathfindRequestQueue) :
    pathfindRequestQueue(pathfindRequestQueue) {}

UnsignedInt PathfindRequestQueueXfer::crc() {
    XferCRC xferCrc;
    xferCrc.open("pathfind_request_queue");
    this->pathfindRequestQueue.crcRequests(xferCrc);
    xferCrc.close();
    return xferCrc.getCRC();
}

void PathfindRequestQueueXfer::save(const TemporaryFile& saveFile) {
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    this->pathfindRequestQueue.xferRequests(xferSave);
    xferSave.close();
}

void PathfindRequestQueueXfer::load(const TemporaryFile& saveFile) {
    XferLoad xferLoad;
    xferLoad.open(saveFile.path().c_str());
    this->pathfindRequestQueue.xferRequests(xferLoad);
    xferLoad.close();
}

Int PathfindRequestQueueXfer::savedQueuedCount(const TemporaryFile& saveFile) const {
    XferLoad xferLoad;
    xferLoad.open(saveFile.path().c_str());
    Int head = 0;
    Int queuedCount = 0;
    xferLoad.xferInt(&head);
    xferLoad.xferInt(&queuedCount);
    xferLoad.close();
    return queuedCount;
}
