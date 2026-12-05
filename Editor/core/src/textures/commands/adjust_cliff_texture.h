#pragma once

namespace end_editor {

    // "terrain.cliff_texture\t<x>,<y>": WorldBuilder's cliff texture mode of the flood fill tool
    // (doCliffAdjustment) at the cell under the point: the steep cells of its texture reached from it get
    // texture coordinates stretched along the slope. One undo step.
    struct AdjustCliffTexture {
        float x = 0;
        float y = 0;

        bool operator==(const AdjustCliffTexture&) const = default;
    };
}
