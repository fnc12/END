#pragma once

namespace end_editor {

    // "terrain.ramp_width\t<width>": the ramp tool's band, world units across (1..1000).
    struct SetRampWidth {
        float width = 40;

        bool operator==(const SetRampWidth&) const = default;
    };
}
