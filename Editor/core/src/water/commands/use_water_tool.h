#pragma once

namespace end_editor {

    // "terrain.tool\twater": the water tool. A right click adds a point of a new water area, or fills
    // one (WaterToolMode); a press on the selected water area moves its points.
    struct UseWaterTool {
        bool operator==(const UseWaterTool&) const = default;
    };
}
