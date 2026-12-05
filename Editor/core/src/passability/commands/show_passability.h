#pragma once

namespace end_editor {

    // "terrain.passability_overlay\t<1|0>": the overlay of the stored passability bits on the map, on or off
    // (WorldBuilder's View > Show Impassable Areas; it is also shown while the Passability tool is the tool).
    struct ShowPassability {
        bool shown = true;

        bool operator==(const ShowPassability&) const = default;
    };
}
