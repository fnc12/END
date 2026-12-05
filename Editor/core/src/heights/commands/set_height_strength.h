#pragma once

namespace end_editor {

    // "terrain.strength\t<height>": how much raise and lower add or take away per application, world
    // units (rounded to whole steps of 0.625: 0.625..13.125, WorldBuilder's 1..21 steps).
    struct SetHeightStrength {
        float strength = 0;

        bool operator==(const SetHeightStrength&) const = default;
    };
}
