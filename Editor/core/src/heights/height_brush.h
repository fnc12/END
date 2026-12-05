#pragma once

#include "heights/height_stroke.h"
#include "heights/height_tool_state.h"
#include "terrain/map_terrain.h"
#include "terrain/terrain_rectangle.h"

#include <cstdint>

namespace end_editor {

    // One application of a height brush at a sample, WorldBuilder's tools' mouseMoved in integers (the
    // weights of BrushFalloff, heights rounded like floor(x + 0.5)):
    // - raise / lower (MoundTool, DigTool): every sample of the brush gets weight x strength steps more
    //   (less), within 0..255;
    // - plateau (BrushTool): the height as it was at the press pulled towards the target by the weight,
    //   never back past what this stroke already made (a raise stays a raise);
    // - smooth (FeatherTool): each sample inside the brush takes rate x 5 / 255 more of the average of the
    //   (2 radius + 1)^2 samples around it as they were at the press; when a sample has taken it all, the
    //   stroke starts again from the heights as they are now.
    // Every sample the brush passes over is set (TerrainHeightWriter): its four cells' passability bits
    // come from the engine's rule.
    class HeightBrush {
      public:
        // The press: what the stroke keeps of the terrain as it is.
        void begin(const MapTerrain& terrain, HeightTool heightTool, HeightStroke& heightStroke) const;

        // The samples and cells one application at (centerX, centerY) may change: the brush's box, its
        // cells one sample further south and west.
        TerrainRectangle reach(const HeightToolState& heightToolState,
                               HeightTool heightTool,
                               std::int32_t centerX,
                               std::int32_t centerY) const;

        void apply(MapTerrain& terrain,
                   const HeightToolState& heightToolState,
                   HeightStroke& heightStroke,
                   std::int32_t centerX,
                   std::int32_t centerY) const;

      private:
        // The brush's box: the first sample (center - sub) and the samples past the last (center + add).
        void extent(const HeightToolState& heightToolState,
                    HeightTool heightTool,
                    std::int32_t& sub,
                    std::int32_t& add) const;
    };
}
