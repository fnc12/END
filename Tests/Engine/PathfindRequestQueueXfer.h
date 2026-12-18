#pragma once

#include "Lib/BaseType.h"

class PathfindRequestQueue;
class TemporaryFile;

// END @build fnc12 17/12/2026 Runs a PathfindRequestQueue's CRC, save and load the way Pathfinder::crc and
// Pathfinder::xfer do, for the tests.
class PathfindRequestQueueXfer {
  public:
    explicit PathfindRequestQueueXfer(PathfindRequestQueue& pathfindRequestQueue);

    UnsignedInt crc();
    void save(const TemporaryFile& saveFile);
    void load(const TemporaryFile& saveFile);

    /// The number of queued objects a saved queue holds (written after its head).
    Int savedQueuedCount(const TemporaryFile& saveFile) const;

  private:
    PathfindRequestQueue& pathfindRequestQueue;
};
