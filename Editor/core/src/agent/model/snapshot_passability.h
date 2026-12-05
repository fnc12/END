#pragma once

#include <string>
#include <vector>

namespace end_editor::agent {

    // The "passability" layer of GET /map/snapshot: the same blocks as the heights, one character each,
    // rows from the south: '#' a cell of it is a cliff (the stored bit, what the game uses), '~' else a
    // cell is under water (a corner below a water area, CELL_WATER), '.' clear; and the region's cells of
    // each kind.
    struct SnapshotPassability {
        int grid = 1;
        std::vector<std::string> rows;
        int cliffCells = 0;
        int waterCells = 0;
        int clearCells = 0;

        bool operator==(const SnapshotPassability&) const = default;
    };
}
