#pragma once

namespace end_editor {

    // What TextureFiller::fill did.
    enum class TextureFillResult {
        filled,
        noTexture,  // the cell is of no texture class (or outside the map)
        sameTexture,  // the cell's class is the new one already
        limit,  // the class cannot be added (the limit says which); replace swaps it when it has fewer tiles
        swapTooLarge,  // replace with a class the map lacks that has more tiles than the old one (WorldBuilder)
    };
}
