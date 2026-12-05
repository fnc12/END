#pragma once

namespace end_editor {

    // A limit of the engine's BlendTileData a texture edit would pass (WorldHeightMap.h, TileData.h): the
    // edit is refused (WorldBuilder's m_warnTooManyTex and m_warnTooManyBlend).
    enum class TextureLimit {
        sourceTiles,  // NUM_SOURCE_TILES: 1024 tiles of all the map's texture classes
        textureClasses,  // NUM_TEXTURE_CLASSES: 256 texture classes
        atlasSpace,  // the classes do not fit the terrain texture (updateTileTexturePositions)
        blendTiles,  // NUM_BLEND_TILES: 16192 blend tiles
    };
}
