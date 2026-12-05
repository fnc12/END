#pragma once

#include "heights/height_tool_state.h"
#include "map_document.h"
#include "polygons/commands/polygon_point.h"
#include "textures/commands/texture_edit.h"
#include "textures/texture_limit.h"
#include "textures/texture_outcome.h"
#include "textures/texture_palette.h"
#include "textures/texture_stroke.h"
#include "textures/texture_tool_state.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // Runs the texture commands on the open map (TextureEdit but the tool itself, which MapEditor sets) and
    // the texture tools' mouse work: Paint's stroke, Fill, Eyedropper and Blend where the mouse is released.
    // An edit is worked out on a copy of the terrain (TexturePainter, TextureFiller, TileOptimizer: the
    // rules of WorldBuilder), then what differs goes into the document through MapDocument::changeTerrain
    // and changeTerrainTables (one undo step). An edit that would pass a limit of the engine is refused
    // with a note and changes nothing: when the blend tiles run out, the tables are optimized first
    // (WorldBuilder's optimizeTiles) and the edit tried again.
    class TextureEditor {
      public:
        // The settings (SetTexture): true when `textureEdit` is one of them. The name as Terrain.ini
        // writes it (EditorCore checked that the game has it).
        bool configure(const TextureEdit& textureEdit, TextureToolState& textureToolState) const;

        // The commands an AI uses (the settings too, as configure()).
        TextureOutcome run(const TextureEdit& textureEdit,
                           MapDocument& document,
                           TextureToolState& textureToolState,
                           const TexturePalette& texturePalette) const;

        // Paint's press: the stroke starts (the document's step is open), the texture's class added to the
        // map when it has none; refused (no stroke) when none is chosen or a limit would be passed.
        TextureOutcome beginStroke(MapDocument& document,
                                   const TextureToolState& textureToolState,
                                   const TexturePalette& texturePalette,
                                   TextureStroke& textureStroke) const;

        // The brush applied from where it was last to the ground point (TileTool's mouseMoved: every half
        // cell on the way, a cell painted once per brush position). True when it painted.
        bool applyBrush(MapDocument& document,
                        const HeightToolState& heightToolState,
                        TextureStroke& textureStroke,
                        const PolygonPoint& polygonPoint) const;

        // Paint's release: the edges of what was painted blended outward (autoBlendOut), the note. On a
        // limit, or when nothing was painted, the stroke's change is taken back (the step stays empty).
        TextureOutcome endStroke(MapDocument& document,
                                 const TextureStroke& textureStroke,
                                 const TexturePalette& texturePalette) const;

        // Fill at a ground point (FloodFillTool's mouseUp).
        TextureOutcome fill(MapDocument& document,
                            const PolygonPoint& polygonPoint,
                            std::string_view texture,
                            bool replace,
                            const TexturePalette& texturePalette) const;

        // Blend at a ground point (AutoEdgeOutTool).
        TextureOutcome
        blend(MapDocument& document, const PolygonPoint& polygonPoint, const TexturePalette& texturePalette) const;

        // Cliff texture at a ground point (FloodFillTool's cliff mode: doCliffAdjustment).
        TextureOutcome cliffTexture(MapDocument& document, const PolygonPoint& polygonPoint) const;

        // Eyedropper: the texture class of the cell's base tile under the point, none when it has none.
        std::optional<std::string> textureAt(const MapDocument& document, const PolygonPoint& polygonPoint) const;

        // The cell under a ground point (border included), none outside the map's cells.
        std::optional<std::array<std::int32_t, 2>> cellAt(const MapTerrain& terrain,
                                                          const PolygonPoint& polygonPoint) const;

        // The note of a refusal for a limit.
        std::string limitNote(TextureLimit textureLimit, const MapTerrain& terrain, std::string_view texture) const;

      private:
        // Paint: the cells whose middle is in the shape, then the blends.
        TextureOutcome
        paint(MapDocument& document, const PaintTexture& paintTexture, const TexturePalette& texturePalette) const;

        // autoBlendOut from each painted cell not yet in a region blended (`work`, its class `name`);
        // false when the blend tiles ran out.
        bool blendPainted(MapTerrain& work,
                          std::string_view name,
                          const std::vector<std::size_t>& paintedCells,
                          const TexturePalette& texturePalette) const;

        // What differs between the document's terrain and `work` put into the document (one step).
        void applyWork(MapDocument& document, const MapTerrain& work) const;

        // The note's counts: cells whose base texture, blend or extra blend differ, and blend tiles added.
        std::string describe(std::string_view what, const MapTerrain& before, const MapTerrain& after) const;

        // The palette's class of that name (as Terrain.ini writes it), nullptr none.
        const GlobalTextureClass* globalClass(const TexturePalette& texturePalette, std::string_view name) const;
    };
}
