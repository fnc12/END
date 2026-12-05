#pragma once

namespace end_editor {

    // "terrain.blend\t<x>,<y>": WorldBuilder's AutoEdgeOutTool at the cell under the point: the edges of its
    // texture's region are blended outward (autoBlendOut). One undo step.
    struct BlendTextureEdges {
        float x = 0;
        float y = 0;

        bool operator==(const BlendTextureEdges&) const = default;
    };
}
