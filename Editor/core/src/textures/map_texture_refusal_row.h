#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_texture_refusals: the palette's textures the open map lacks that would be refused right now
    // (TextureClassAllocator::check): name, the Terrain.ini type; texture_limit, the limit it would pass
    // ("source_tiles", "texture_classes", "atlas_space"); note, the reason in plain words (the palette's tooltip
    // and "?"). A texture not listed fits (or the map has it).
    struct MapTextureRefusalRow {
        std::int64_t id = 0;
        std::string name;
        std::string textureLimit;
        std::string note;
    };
}
