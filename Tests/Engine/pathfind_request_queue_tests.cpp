// END @build fnc12 17/12/2026 The pathfinder's queue of path requests (PathfindRequestQueue) with its dependencies
// given through its constructor: a fake of the pathfinder's services (FakePathfindServices) and the frame's cell
// counter. Which objects wait, in which order, and what a save keeps of them. Serving a queued object needs its AI
// (TheGameLogic finds it), so only the empty queue is served here.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameLogic/Pathfinder/PathfindRequestQueue.h"

#include "FakePathfindServices.h"
#include "PathfindRequestQueueXfer.h"
#include "TemporaryFile.h"

TEST_CASE("An object already waiting for its path is not queued a second time", "[engine][pathfinder][queue]") {
    FakePathfindServices fakePathfindServices;
    Int cumulativeCellsAllocated = 0;
    PathfindRequestQueue pathfindRequestQueue(fakePathfindServices, cumulativeCellsAllocated);
    pathfindRequestQueue.reset();

    CHECK(pathfindRequestQueue.queueForPath(static_cast<ObjectID>(7)));
    CHECK(pathfindRequestQueue.queueForPath(static_cast<ObjectID>(7)));
    CHECK(pathfindRequestQueue.queueForPath(static_cast<ObjectID>(9)));

    const TemporaryFile saveFile("queue_duplicates.sav");
    PathfindRequestQueueXfer(pathfindRequestQueue).save(saveFile);
    CHECK(PathfindRequestQueueXfer(pathfindRequestQueue).savedQueuedCount(saveFile) == 2);
}

TEST_CASE("The queue holds one object less than its slots and refuses the next", "[engine][pathfinder][queue]") {
    FakePathfindServices fakePathfindServices;
    Int cumulativeCellsAllocated = 0;
    PathfindRequestQueue pathfindRequestQueue(fakePathfindServices, cumulativeCellsAllocated);
    pathfindRequestQueue.reset();

    for (Int objectNumber = 1; objectNumber < PATHFIND_QUEUE_LEN; ++objectNumber) {
        REQUIRE(pathfindRequestQueue.queueForPath(static_cast<ObjectID>(objectNumber)));
    }
    CHECK_FALSE(pathfindRequestQueue.queueForPath(static_cast<ObjectID>(PATHFIND_QUEUE_LEN)));
}

TEST_CASE("A loaded queue holds the saved objects in their order and knows it came from a save",
          "[engine][pathfinder][queue]") {
    FakePathfindServices fakePathfindServices;
    Int cumulativeCellsAllocated = 0;
    PathfindRequestQueue savedPathfindRequestQueue(fakePathfindServices, cumulativeCellsAllocated);
    savedPathfindRequestQueue.reset();
    savedPathfindRequestQueue.queueForPath(static_cast<ObjectID>(30));
    savedPathfindRequestQueue.queueForPath(static_cast<ObjectID>(10));
    savedPathfindRequestQueue.queueForPath(static_cast<ObjectID>(20));
    const TemporaryFile saveFile("queue_round_trip.sav");
    PathfindRequestQueueXfer(savedPathfindRequestQueue).save(saveFile);
    CHECK_FALSE(savedPathfindRequestQueue.isQueueFromSave());

    PathfindRequestQueue loadedPathfindRequestQueue(fakePathfindServices, cumulativeCellsAllocated);
    loadedPathfindRequestQueue.reset();
    PathfindRequestQueueXfer(loadedPathfindRequestQueue).load(saveFile);
    CHECK(loadedPathfindRequestQueue.isQueueFromSave());
    CHECK(PathfindRequestQueueXfer(loadedPathfindRequestQueue).crc() ==
          PathfindRequestQueueXfer(savedPathfindRequestQueue).crc());

    PathfindRequestQueue otherOrderPathfindRequestQueue(fakePathfindServices, cumulativeCellsAllocated);
    otherOrderPathfindRequestQueue.reset();
    otherOrderPathfindRequestQueue.queueForPath(static_cast<ObjectID>(10));
    otherOrderPathfindRequestQueue.queueForPath(static_cast<ObjectID>(30));
    otherOrderPathfindRequestQueue.queueForPath(static_cast<ObjectID>(20));
    CHECK(PathfindRequestQueueXfer(otherOrderPathfindRequestQueue).crc() !=
          PathfindRequestQueueXfer(savedPathfindRequestQueue).crc());
}

TEST_CASE("Serving an empty queue starts the frame's cell budget at zero and asks the pathfinder nothing",
          "[engine][pathfinder][queue]") {
    FakePathfindServices fakePathfindServices;
    Int cumulativeCellsAllocated = 1234;
    PathfindRequestQueue pathfindRequestQueue(fakePathfindServices, cumulativeCellsAllocated);
    pathfindRequestQueue.reset();

    pathfindRequestQueue.processPathfindQueue();
    CHECK(cumulativeCellsAllocated == 0);
    CHECK(fakePathfindServices.requestCount == 0);
}

TEST_CASE("reset empties the queue", "[engine][pathfinder][queue]") {
    FakePathfindServices fakePathfindServices;
    Int cumulativeCellsAllocated = 0;
    PathfindRequestQueue pathfindRequestQueue(fakePathfindServices, cumulativeCellsAllocated);
    pathfindRequestQueue.reset();
    pathfindRequestQueue.queueForPath(static_cast<ObjectID>(5));
    pathfindRequestQueue.reset();

    const TemporaryFile saveFile("queue_reset.sav");
    PathfindRequestQueueXfer(pathfindRequestQueue).save(saveFile);
    CHECK(PathfindRequestQueueXfer(pathfindRequestQueue).savedQueuedCount(saveFile) == 0);
}
