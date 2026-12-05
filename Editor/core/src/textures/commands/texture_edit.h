#pragma once

// The texture commands ("terrain.tool" of a texture tool, "terrain.texture", and the commands an AI uses:
// "terrain.paint", "terrain.fill", "terrain.blend", "terrain.cliff_texture") as typed values: read once at
// the C ABI boundary (TextureCommandParser), run by the map editor (TextureEditor). Each of the last four is
// one undo step of the map's history.

#include "adjust_cliff_texture.h"
#include "blend_texture_edges.h"
#include "fill_texture.h"
#include "paint_texture.h"
#include "set_texture.h"
#include "use_texture_tool.h"

#include <variant>

namespace end_editor {

    using TextureEdit =
        std::variant<UseTextureTool, SetTexture, PaintTexture, FillTexture, BlendTextureEdges, AdjustCliffTexture>;
}
