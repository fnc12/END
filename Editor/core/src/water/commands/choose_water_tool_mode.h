#pragma once

#include "water/water_tool_mode.h"

namespace end_editor {

    // "water.mode\t<area|fill>": what the water tool's right click does.
    struct ChooseWaterToolMode {
        WaterToolMode waterToolMode = WaterToolMode::area;

        bool operator==(const ChooseWaterToolMode&) const = default;
    };
}
