#pragma once

namespace end_editor {

    // "water.tool_height\t<height>": the height the water tool gives a new water area (world units,
    // rounded to whole ones).
    struct SetWaterToolHeight {
        float height = 0;

        bool operator==(const SetWaterToolHeight&) const = default;
    };
}
