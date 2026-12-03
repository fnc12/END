#pragma once

namespace end_editor {

    // The per-cell indices of BlendTileData that point into a table, and that the engine resets to 0
    // when they are out of its range (WorldHeightMap's "patch bad maps").
    enum class TerrainCellLayer {
        blendTile,
        extraBlendTile,
        cliffInfo,
    };
}
