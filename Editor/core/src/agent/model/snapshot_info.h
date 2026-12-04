#pragma once

#include <string>

namespace end_editor::agent {

    // The "info" of GET /map/snapshot: the map's name, its size in samples with the border, the
    // playable area in world units (x0, y0 is the origin of every position), the ground's height range.
    struct SnapshotInfo {
        std::string name;
        int width = 0;
        int height = 0;
        int border = 0;
        double playableX0 = 0;
        double playableY0 = 0;
        double playableX1 = 0;
        double playableY1 = 0;
        double lowestHeight = 0;
        double highestHeight = 0;

        bool operator==(const SnapshotInfo&) const = default;
    };
}
