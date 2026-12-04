#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace end_editor::agent {

    // A water area of GET /map/snapshot's "water" layer: its id and name, the river flag, its height
    // (point 0's z, what the game uses), its points (whole world units, x, y, z), and the playable cells
    // the pathfinder makes water because of it: a cell with a corner where this water area is the
    // point's water and the ground is below it (Pathfinder::classifyMapCell, CELL_WATER).
    struct SnapshotWaterArea {
        std::int64_t id = 0;
        std::string name;
        bool river = false;
        double height = 0;
        std::vector<std::array<int, 3>> points;
        int cellsUnderWater = 0;

        bool operator==(const SnapshotWaterArea&) const = default;
    };
}
