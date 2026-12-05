#pragma once

#include <vector>

namespace end_editor::agent {

    // The "heights" layer of GET /map/snapshot: the region in blocks of `grid` x `grid` cells (columns x
    // rows of them, row by row from the south; the first block's south-west corner at origin, world units),
    // each the lowest, mean and highest ground of the samples at its cells' corners (world units).
    struct SnapshotHeights {
        int grid = 1;
        double originX = 0;
        double originY = 0;
        int columns = 0;
        int rows = 0;
        std::vector<double> lowest;
        std::vector<double> mean;
        std::vector<double> highest;

        bool operator==(const SnapshotHeights&) const = default;
    };
}
