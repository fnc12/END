#pragma once

namespace end_editor {

    // What the water tool's right click does (WorldBuilder's water options: the "creating water areas"
    // check box off or on): `area` right-clicks the points of a new water area, `fill` makes one at
    // the click by tracing where the water height meets the terrain.
    enum class WaterToolMode {
        area,
        fill,
    };
}
