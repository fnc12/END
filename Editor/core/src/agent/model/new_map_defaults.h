#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace end_editor::agent {

    // What map.new starts with and allows (the new_map row): GET /new_map.
    struct NewMapDefaults {
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::int32_t border = 0;
        double baseHeight = 0;
        std::string texture;
        std::int32_t startPositions = 0;
        std::int32_t waterHeight = 0;
        std::int32_t sides = 0;
        std::int32_t largestSide = 0;
        std::vector<std::int32_t> sizePresets;
        std::int64_t transferLimit = 0;

        bool operator==(const NewMapDefaults&) const = default;
    };
}
