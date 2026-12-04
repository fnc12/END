#pragma once

#include "water/water_tool_mode.h"

#include <cstdint>

namespace end_editor {

    // The water tool's settings (a part of MapEditor::State, the map_editor row): what a right click
    // does and the height a new water area gets, in whole world units like WorldBuilder's water options
    // (their default is 7).
    struct WaterToolState {
        WaterToolMode waterToolMode = WaterToolMode::area;
        std::int32_t height = 7;

        bool operator==(const WaterToolState&) const = default;
    };
}
