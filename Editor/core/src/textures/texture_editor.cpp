#include "textures/texture_editor.h"

#include "heights/brush_falloff.h"
#include "map_file.h"
#include "overloaded.h"
#include "terrain/shape_distance.h"
#include "terrain/terrain_block_copier.h"
#include "textures/cliff_texture_mapper.h"
#include "textures/paint_brush.h"
#include "textures/texture_class_allocator.h"
#include "textures/texture_filler.h"
#include "textures/texture_limits.h"
#include "textures/texture_painter.h"
#include "textures/tile_optimizer.h"

#include <algorithm>
#include <cmath>

namespace end_editor {

    namespace {
        // Paint's stroke applies the brush every half cell between two mouse positions (WorldBuilder's
        // TileTool steps every 2 pixels of the view between them).
        constexpr double strokeStep = mapXYFactor / 2;

        TextureOutcome refused(std::string note) {
            return TextureOutcome{false, std::move(note), true};
        }
    }

    const GlobalTextureClass* TextureEditor::globalClass(const TexturePalette& texturePalette,
                                                         std::string_view name) const {
        const auto& globalTextureClasses = texturePalette.globalTextureClasses;
        const auto found = std::find_if(globalTextureClasses.begin(),
                                        globalTextureClasses.end(),
                                        [&](const GlobalTextureClass& globalTextureClass) {
                                            return globalTextureClass.name == name;
                                        });
        return found == globalTextureClasses.end() ? nullptr : &*found;
    }

    std::optional<std::array<std::int32_t, 2>> TextureEditor::cellAt(const MapTerrain& terrain,
                                                                     const PolygonPoint& polygonPoint) const {
        if (!std::isfinite(polygonPoint.x) || !std::isfinite(polygonPoint.y)) {
            return std::nullopt;
        }
        const auto x = std::int64_t(std::floor(double(polygonPoint.x) / mapXYFactor)) + terrain.border;
        const auto y = std::int64_t(std::floor(double(polygonPoint.y) / mapXYFactor)) + terrain.border;
        if (x < 0 || y < 0 || x >= terrain.width - 1 || y >= terrain.height - 1) {
            return std::nullopt;
        }
        return std::array<std::int32_t, 2>{std::int32_t(x), std::int32_t(y)};
    }

    std::string
    TextureEditor::limitNote(TextureLimit textureLimit, const MapTerrain& terrain, std::string_view texture) const {
        const std::string name(texture);
        switch (textureLimit) {
            case TextureLimit::sourceTiles:
                return "Refused: with " + name + " the map would pass the engine's limit of " +
                       std::to_string(numSourceTiles) + " texture tiles (NUM_SOURCE_TILES); its " +
                       std::to_string(terrain.textureClasses.size()) + " texture classes have " +
                       std::to_string(terrain.bitmapTileCount) +
                       ". Fill with replace puts it in place of one of the map's textures";
            case TextureLimit::textureClasses:
                return "Refused: with " + name + " the map would pass the engine's limit of " +
                       std::to_string(numTextureClasses) +
                       " texture classes (NUM_TEXTURE_CLASSES). Fill with replace puts it in place of one of "
                       "the map's textures";
            case TextureLimit::atlasSpace:
                return "Refused: with " + name + " the map's " + std::to_string(terrain.textureClasses.size() + 1) +
                       " texture classes would not fit the engine's terrain texture (" +
                       std::to_string(atlasTilesPerRow) + " x " + std::to_string(atlasTilesPerRow) +
                       " tiles, updateTileTexturePositions). Fill with replace puts it in place of one of the "
                       "map's textures";
            case TextureLimit::blendTiles:
                return "Refused: the blends would pass the engine's limit of " + std::to_string(numBlendTiles) +
                       " blend tiles (NUM_BLEND_TILES), even with the tables optimized";
        }
        return "Refused: a limit of the engine";
    }

    bool TextureEditor::configure(const TextureEdit& textureEdit, TextureToolState& textureToolState) const {
        if (const auto* setTexture = std::get_if<SetTexture>(&textureEdit)) {
            textureToolState.texture = setTexture->texture;
            return true;
        }
        return std::holds_alternative<UseTextureTool>(textureEdit);
    }

    TextureOutcome TextureEditor::run(const TextureEdit& textureEdit,
                                      MapDocument& document,
                                      TextureToolState& textureToolState,
                                      const TexturePalette& texturePalette) const {
        return std::visit(
            Overloaded{[&](const PaintTexture& paintTexture) {
                           return this->paint(document, paintTexture, texturePalette);
                       },
                       [&](const FillTexture& fillTexture) {
                           return this->fill(document,
                                             PolygonPoint{fillTexture.x, fillTexture.y},
                                             fillTexture.texture,
                                             fillTexture.replace,
                                             texturePalette);
                       },
                       [&](const BlendTextureEdges& blendTextureEdges) {
                           return this->blend(document,
                                              PolygonPoint{blendTextureEdges.x, blendTextureEdges.y},
                                              texturePalette);
                       },
                       [&](const AdjustCliffTexture& adjustCliffTexture) {
                           return this->cliffTexture(document,
                                                     PolygonPoint{adjustCliffTexture.x, adjustCliffTexture.y});
                       },
                       [&](const auto&) {
                           return TextureOutcome{this->configure(textureEdit, textureToolState), "", false};
                       }},
            textureEdit);
    }

    bool TextureEditor::blendPainted(MapTerrain& work,
                                     std::string_view name,
                                     const std::vector<std::size_t>& paintedCells,
                                     const TexturePalette& texturePalette) const {
        const auto textureClass = TextureClassAllocator().find(work, name);
        if (textureClass < 0) {
            return true;
        }
        TexturePainter texturePainter(work, texturePalette.use3WayTerrainBlends);
        std::vector<std::uint8_t> region(std::size_t(work.width) * std::size_t(work.height), 0);
        for (const auto cell: paintedCells) {
            const auto x = std::int32_t(cell % std::size_t(work.width));
            const auto y = std::int32_t(cell / std::size_t(work.width));
            if (region.at(cell) || texturePainter.textureClass(x, y, false) != textureClass) {
                continue;
            }
            texturePainter.autoBlendOut(x, y, region);
        }
        return !texturePainter.blendTilesFull();
    }

    void TextureEditor::applyWork(MapDocument& document, const MapTerrain& work) const {
        const auto& terrain = document.terrain();
        std::int32_t x0 = terrain.width;
        std::int32_t y0 = terrain.height;
        std::int32_t x1 = 0;
        std::int32_t y1 = 0;
        for (std::int32_t y = 0; y < terrain.height; ++y) {
            for (std::int32_t x = 0; x < terrain.width; ++x) {
                const auto cell = std::size_t(y) * std::size_t(terrain.width) + std::size_t(x);
                if (terrain.tileIndexes.at(cell) != work.tileIndexes.at(cell) ||
                    terrain.blendTileIndexes.at(cell) != work.blendTileIndexes.at(cell) ||
                    terrain.extraBlendTileIndexes.at(cell) != work.extraBlendTileIndexes.at(cell) ||
                    terrain.cliffInfoIndexes.at(cell) != work.cliffInfoIndexes.at(cell)) {
                    x0 = std::min(x0, x);
                    y0 = std::min(y0, y);
                    x1 = std::max(x1, x + 1);
                    y1 = std::max(y1, y + 1);
                }
            }
        }
        const TerrainBlockCopier terrainBlockCopier;
        auto workTables = terrainBlockCopier.copyTables(work);
        const bool tablesChanged = terrainBlockCopier.copyTables(terrain) != workTables;
        document.begin();
        if (tablesChanged) {
            document.changeTerrainTables([&](MapTerrain& changedTerrain) {
                terrainBlockCopier.restoreTables(changedTerrain, workTables);
            });
        }
        if (x0 < x1 && y0 < y1) {
            document.changeTerrain(TerrainRectangle{x0, y0, x1, y1}, [&](MapTerrain& changedTerrain) {
                for (auto y = y0; y < y1; ++y) {
                    const auto first = std::ptrdiff_t(std::size_t(y) * std::size_t(work.width) + std::size_t(x0));
                    const auto count = std::ptrdiff_t(x1 - x0);
                    const auto copyRow = [&](const std::vector<std::int16_t>& from, std::vector<std::int16_t>& to) {
                        std::copy_n(from.begin() + first, count, to.begin() + first);
                    };
                    copyRow(work.tileIndexes, changedTerrain.tileIndexes);
                    copyRow(work.blendTileIndexes, changedTerrain.blendTileIndexes);
                    copyRow(work.extraBlendTileIndexes, changedTerrain.extraBlendTileIndexes);
                    copyRow(work.cliffInfoIndexes, changedTerrain.cliffInfoIndexes);
                }
            });
        }
        document.commit();
    }

    std::string
    TextureEditor::describe(std::string_view what, const MapTerrain& before, const MapTerrain& after) const {
        std::int64_t painted = 0;
        std::int64_t blended = 0;
        for (std::size_t cell = 0; cell < after.tileIndexes.size(); ++cell) {
            if (before.tileIndexes.at(cell) != after.tileIndexes.at(cell)) {
                ++painted;
            } else if (before.blendTileIndexes.at(cell) != after.blendTileIndexes.at(cell) ||
                       before.extraBlendTileIndexes.at(cell) != after.extraBlendTileIndexes.at(cell)) {
                ++blended;
            }
        }
        std::string note(what);
        note += ": " + std::to_string(painted) + (painted == 1 ? " cell" : " cells") + " of another texture, " +
                std::to_string(blended) + " more blended";
        for (const auto& textureClass: after.textureClasses) {
            if (TextureClassAllocator().find(before, textureClass.name) < 0) {
                note += "; texture class " + textureClass.name + " added (" + std::to_string(textureClass.numTiles) +
                        " tiles, " + std::to_string(after.bitmapTileCount) + " of " + std::to_string(numSourceTiles) +
                        " used)";
            }
        }
        const auto blendTilesBefore = std::max<std::int64_t>(std::int64_t(before.blendTiles.size()), 1);
        const auto blendTilesAfter = std::max<std::int64_t>(std::int64_t(after.blendTiles.size()), 1);
        if (blendTilesAfter != blendTilesBefore) {
            note += "; blend tiles " + std::to_string(blendTilesBefore - 1) + " -> " +
                    std::to_string(blendTilesAfter - 1) + " of " + std::to_string(numBlendTiles);
        }
        return note;
    }

    TextureOutcome TextureEditor::paint(MapDocument& document,
                                        const PaintTexture& paintTexture,
                                        const TexturePalette& texturePalette) const {
        const auto& terrain = document.terrain();
        if (terrain.blendTileVersion == 0 || terrain.tileIndexes.empty()) {
            return refused("The map has no BlendTileData: nothing to paint");
        }
        const auto* globalTextureClass = this->globalClass(texturePalette, paintTexture.texture);
        if (!globalTextureClass) {
            return refused("terrain.paint: the game has no image of " + paintTexture.texture +
                           " (Art/Terrain): it cannot be painted");
        }
        if (globalTextureClass->blendEdge) {
            return refused("terrain.paint: " + paintTexture.texture +
                           " is a BlendEdges texture (a custom blend edge), not one to paint");
        }
        // The cells whose middle is in the shape, row by row from the south.
        const ShapeDistance shapeDistance;
        std::int64_t boundX0 = 0;
        std::int64_t boundY0 = 0;
        std::int64_t boundX1 = 0;
        std::int64_t boundY1 = 0;
        shapeDistance.bounds(paintTexture.terrainShape, boundX0, boundY0, boundX1, boundY1);
        const auto cellUnits = std::int64_t(mapXYFactor * 16);
        const auto firstX = std::max<std::int64_t>(boundX0 / cellUnits - 1 + terrain.border, 0);
        const auto firstY = std::max<std::int64_t>(boundY0 / cellUnits - 1 + terrain.border, 0);
        const auto lastX = std::min<std::int64_t>(boundX1 / cellUnits + 1 + terrain.border, terrain.width - 2);
        const auto lastY = std::min<std::int64_t>(boundY1 / cellUnits + 1 + terrain.border, terrain.height - 2);
        std::vector<std::size_t> paintedCells;
        for (auto y = firstY; y <= lastY; ++y) {
            for (auto x = firstX; x <= lastX; ++x) {
                const auto middleX = (x - terrain.border) * cellUnits + cellUnits / 2;
                const auto middleY = (y - terrain.border) * cellUnits + cellUnits / 2;
                if (shapeDistance.distance(paintTexture.terrainShape, middleX, middleY) == 0) {
                    paintedCells.push_back(std::size_t(y) * std::size_t(terrain.width) + std::size_t(x));
                }
            }
        }
        if (paintedCells.empty()) {
            return refused("The shape holds the middle of no cell of the map: nothing painted");
        }
        // On a copy: the class added, the cells painted, the edges blended. When the blend tiles run out,
        // once more with the tables optimized first.
        std::optional<TextureLimit> textureLimit;
        std::optional<MapTerrain> result;
        for (const bool optimizeFirst: {false, true}) {
            auto work = terrain;
            if (optimizeFirst) {
                TileOptimizer().optimize(work, texturePalette.globalTextureClasses);
            }
            textureLimit.reset();
            const auto textureClass = TextureClassAllocator().allocate(work, *globalTextureClass, textureLimit);
            if (!textureClass) {
                return refused(this->limitNote(*textureLimit, terrain, paintTexture.texture));
            }
            TexturePainter texturePainter(work, texturePalette.use3WayTerrainBlends);
            for (const auto cell: paintedCells) {
                texturePainter.setTileIndex(std::int32_t(cell % std::size_t(work.width)),
                                            std::int32_t(cell / std::size_t(work.width)),
                                            *textureClass);
            }
            if (!paintTexture.autoBlend ||
                this->blendPainted(work, paintTexture.texture, paintedCells, texturePalette)) {
                result = std::move(work);
                break;
            }
        }
        if (!result) {
            return refused(this->limitNote(TextureLimit::blendTiles, terrain, paintTexture.texture));
        }
        const auto before = terrain;
        this->applyWork(document, *result);
        return TextureOutcome{true, this->describe("Paint " + paintTexture.texture, before, document.terrain()), false};
    }

    TextureOutcome TextureEditor::beginStroke(MapDocument& document,
                                              const TextureToolState& textureToolState,
                                              const TexturePalette& texturePalette,
                                              TextureStroke& textureStroke) const {
        const auto& terrain = document.terrain();
        if (terrain.blendTileVersion == 0 || terrain.tileIndexes.empty()) {
            return refused("The map has no BlendTileData: nothing to paint");
        }
        if (textureToolState.texture.empty()) {
            return refused("Choose a texture to paint with first");
        }
        const auto* globalTextureClass = this->globalClass(texturePalette, textureToolState.texture);
        if (!globalTextureClass) {
            return refused("The game has no image of " + textureToolState.texture +
                           " (Art/Terrain): it cannot be painted");
        }
        if (globalTextureClass->blendEdge) {
            return refused(textureToolState.texture +
                           " is a BlendEdges texture (a custom blend edge), not one to paint");
        }
        const TextureClassAllocator textureClassAllocator;
        if (const auto textureLimit = textureClassAllocator.check(terrain, *globalTextureClass)) {
            return refused(this->limitNote(*textureLimit, terrain, textureToolState.texture));
        }
        if (textureClassAllocator.find(terrain, globalTextureClass->name) < 0) {
            document.changeTerrainTables([&](MapTerrain& changedTerrain) {
                std::optional<TextureLimit> textureLimit;
                textureClassAllocator.allocate(changedTerrain, *globalTextureClass, textureLimit);
            });
        }
        textureStroke = TextureStroke{};
        textureStroke.texture = globalTextureClass->name;
        textureStroke.paintedMask.assign(std::size_t(terrain.width) * std::size_t(terrain.height), 0);
        return TextureOutcome{true, "", false};
    }

    bool TextureEditor::applyBrush(MapDocument& document,
                                   const HeightToolState& heightToolState,
                                   TextureStroke& textureStroke,
                                   const PolygonPoint& polygonPoint) const {
        const auto& terrain = document.terrain();
        const auto textureClass = TextureClassAllocator().find(terrain, textureStroke.texture);
        if (textureClass < 0 || terrain.tileIndexes.empty()) {
            return false;
        }
        const auto from = textureStroke.lastPoint.value_or(polygonPoint);
        const auto dx = double(polygonPoint.x) - double(from.x);
        const auto dy = double(polygonPoint.y) - double(from.y);
        const auto steps = std::max(1, int(std::ceil(std::hypot(dx, dy) / strokeStep)));
        const auto width = heightToolState.width;
        const BrushFalloff brushFalloff;
        const PaintBrush paintBrush;
        // A brush one cell wide is WorldBuilder's Tile tool (setTileNdx's singleTile): the cell joins the
        // stretched cliff cells next to it, which may add cliff infos (the tables go into the step first).
        const bool singleTile = width == 1;
        if (singleTile) {
            document.changeTerrainTables([](MapTerrain&) {});
        }
        bool painted = false;
        for (int step = 1; step <= steps; ++step) {
            const PolygonPoint at{float(double(from.x) + dx * step / steps), float(double(from.y) + dy * step / steps)};
            std::int32_t centerX = 0;
            std::int32_t centerY = 0;
            brushFalloff.centerIndex(terrain, at, width, centerX, centerY);
            if (textureStroke.lastCenterX == centerX && textureStroke.lastCenterY == centerY) {
                continue;
            }
            textureStroke.lastCenterX = centerX;
            textureStroke.lastCenterY = centerY;
            const auto minX = centerX - width / 2;
            const auto minY = centerY - width / 2;
            document.changeTerrain(TerrainRectangle{minX, minY, minX + width, minY + width},
                                   [&](MapTerrain& changedTerrain) {
                                       TexturePainter texturePainter(changedTerrain, true);
                                       paintBrush.forEachCell(
                                           changedTerrain,
                                           heightToolState.brushShape,
                                           width,
                                           centerX,
                                           centerY,
                                           [&](std::int32_t x, std::int32_t y) {
                                               if (singleTile) {
                                                   texturePainter.setSingleTileIndex(x, y, textureClass);
                                               } else {
                                                   texturePainter.setTileIndex(x, y, textureClass);
                                               }
                                               const auto cell =
                                                   std::size_t(y) * std::size_t(changedTerrain.width) + std::size_t(x);
                                               if (!textureStroke.paintedMask.at(cell)) {
                                                   textureStroke.paintedMask.at(cell) = 1;
                                                   textureStroke.paintedCells.push_back(cell);
                                               }
                                           });
                                   });
            painted = true;
        }
        textureStroke.lastPoint = polygonPoint;
        return painted;
    }

    TextureOutcome TextureEditor::endStroke(MapDocument& document,
                                            const TextureStroke& textureStroke,
                                            const TexturePalette& texturePalette) const {
        if (textureStroke.paintedCells.empty()) {
            // Nothing painted (the press was off the map): the class the press added goes too.
            document.revertOpenTerrain();
            return TextureOutcome{false, "", false};
        }
        std::optional<MapTerrain> result;
        for (const bool optimizeFirst: {false, true}) {
            auto work = document.terrain();
            if (optimizeFirst) {
                TileOptimizer().optimize(work, texturePalette.globalTextureClasses);
            }
            if (this->blendPainted(work, textureStroke.texture, textureStroke.paintedCells, texturePalette)) {
                result = std::move(work);
                break;
            }
        }
        if (!result) {
            document.revertOpenTerrain();
            return refused(this->limitNote(TextureLimit::blendTiles, document.terrain(), textureStroke.texture));
        }
        const auto painted = textureStroke.paintedCells.size();
        const auto before = document.terrain();
        this->applyWork(document, *result);
        auto note = this->describe("Paint " + textureStroke.texture + " (" + std::to_string(painted) +
                                       (painted == 1 ? " cell" : " cells") + " under the brush), edges blended",
                                   before,
                                   document.terrain());
        return TextureOutcome{true, std::move(note), false};
    }

    TextureOutcome TextureEditor::fill(MapDocument& document,
                                       const PolygonPoint& polygonPoint,
                                       std::string_view texture,
                                       bool replace,
                                       const TexturePalette& texturePalette) const {
        const auto& terrain = document.terrain();
        const std::string name(texture);
        if (terrain.blendTileVersion == 0 || terrain.tileIndexes.empty()) {
            return refused("The map has no BlendTileData: nothing to fill");
        }
        if (name.empty()) {
            return refused("Choose a texture to fill with first");
        }
        const auto cell = this->cellAt(terrain, polygonPoint);
        if (!cell) {
            return refused("Fill: the point is outside the map's cells");
        }
        const auto* globalTextureClass = this->globalClass(texturePalette, name);
        if (!globalTextureClass) {
            return refused("Fill: the game has no image of " + name + " (Art/Terrain): it cannot be painted");
        }
        if (globalTextureClass->blendEdge) {
            return refused("Fill: " + name + " is a BlendEdges texture (a custom blend edge), not one to paint");
        }
        for (const bool optimizeFirst: {false, true}) {
            auto work = terrain;
            if (optimizeFirst) {
                TileOptimizer().optimize(work, texturePalette.globalTextureClasses);
            }
            std::optional<TextureLimit> textureLimit;
            const auto textureFillResult = TextureFiller().fill(work,
                                                                cell->at(0),
                                                                cell->at(1),
                                                                *globalTextureClass,
                                                                replace,
                                                                texturePalette.use3WayTerrainBlends,
                                                                texturePalette.globalTextureClasses,
                                                                textureLimit);
            switch (textureFillResult) {
                case TextureFillResult::filled: {
                    const auto before = terrain;
                    this->applyWork(document, work);
                    return TextureOutcome{true,
                                          this->describe(std::string(replace ? "Fill (replace) " : "Fill ") + name,
                                                         before,
                                                         document.terrain()),
                                          false};
                }
                case TextureFillResult::noTexture:
                    return refused("Fill: the cell there shows no texture class of the map");
                case TextureFillResult::sameTexture:
                    return TextureOutcome{false, "Fill: the region there is " + name + " already", false};
                case TextureFillResult::swapTooLarge:
                    return refused("Fill with replace: " + name +
                                   " is not on the map and has more tiles than the texture it would replace; "
                                   "WorldBuilder swaps a texture only for one of no more tiles");
                case TextureFillResult::limit:
                    if (textureLimit && *textureLimit != TextureLimit::blendTiles) {
                        return refused(this->limitNote(*textureLimit, terrain, name));
                    }
                    break;  // the blend tiles ran out: again with the tables optimized
            }
        }
        return refused(this->limitNote(TextureLimit::blendTiles, terrain, name));
    }

    TextureOutcome TextureEditor::blend(MapDocument& document,
                                        const PolygonPoint& polygonPoint,
                                        const TexturePalette& texturePalette) const {
        const auto& terrain = document.terrain();
        if (terrain.blendTileVersion == 0 || terrain.tileIndexes.empty()) {
            return refused("The map has no BlendTileData: nothing to blend");
        }
        const auto cell = this->cellAt(terrain, polygonPoint);
        if (!cell) {
            return refused("Blend: the point is outside the map's cells");
        }
        for (const bool optimizeFirst: {false, true}) {
            auto work = terrain;
            if (optimizeFirst) {
                TileOptimizer().optimize(work, texturePalette.globalTextureClasses);
            }
            TexturePainter texturePainter(work, texturePalette.use3WayTerrainBlends);
            if (texturePainter.textureClass(cell->at(0), cell->at(1), false) < 0) {
                return refused("Blend: the cell there is blended already; click a cell of the region whose edges "
                               "to blend (WorldBuilder's Auto Edge Out starts from an unblended one)");
            }
            std::vector<std::uint8_t> region;
            texturePainter.autoBlendOut(cell->at(0), cell->at(1), region);
            if (!texturePainter.blendTilesFull()) {
                const auto before = terrain;
                this->applyWork(document, work);
                return TextureOutcome{true, this->describe("Blend edges", before, document.terrain()), false};
            }
        }
        return refused(this->limitNote(TextureLimit::blendTiles, terrain, ""));
    }

    TextureOutcome TextureEditor::cliffTexture(MapDocument& document, const PolygonPoint& polygonPoint) const {
        const auto& terrain = document.terrain();
        if (terrain.blendTileVersion == 0 || terrain.tileIndexes.empty()) {
            return refused("The map has no BlendTileData: no cliff texture to adjust");
        }
        const auto cell = this->cellAt(terrain, polygonPoint);
        if (!cell) {
            return refused("Cliff texture: the point is outside the map's cells");
        }
        auto work = terrain;
        TexturePainter texturePainter(work, true);
        CliffTextureMapper cliffTextureMapper(work, texturePainter);
        if (!cliffTextureMapper.adjust(cell->at(0), cell->at(1))) {
            return refused("Cliff texture: the cell there shows no texture class of the map");
        }
        if (cliffTextureMapper.cliffInfosFull()) {
            return refused("Refused: the cliff texture would pass the engine's limit of " +
                           std::to_string(numCliffInfo) + " cliff infos (NUM_CLIFF_INFO)");
        }
        // Cells stretched now (steep ones and flat ones joining them), cells no longer stretched.
        std::int64_t stretched = 0;
        std::int64_t flat = 0;
        for (std::size_t index = 0; index < work.cliffInfoIndexes.size(); ++index) {
            if (work.cliffInfoIndexes.at(index) == terrain.cliffInfoIndexes.at(index)) {
                continue;
            }
            if (work.cliffInfoIndexes.at(index) == 0) {
                ++flat;
            } else {
                ++stretched;
            }
        }
        if (stretched == 0 && flat == 0) {
            return TextureOutcome{false,
                                  "Cliff texture: no steep cell of that texture there (a cell is stretched when two "
                                  "of its corners are more than 7.5 world units apart)",
                                  false};
        }
        const auto before = terrain;
        this->applyWork(document, work);
        return TextureOutcome{true,
                              "Cliff texture: " + std::to_string(stretched) + (stretched == 1 ? " cell" : " cells") +
                                  " with stretched texture coordinates, " + std::to_string(flat) +
                                  " no longer stretched; cliff infos " +
                                  std::to_string(std::max<std::size_t>(before.cliffInfos.size(), 1) - 1) + " -> " +
                                  std::to_string(std::max<std::size_t>(document.terrain().cliffInfos.size(), 1) - 1) +
                                  " of " + std::to_string(numCliffInfo),
                              false};
    }

    std::optional<std::string> TextureEditor::textureAt(const MapDocument& document,
                                                        const PolygonPoint& polygonPoint) const {
        const auto& terrain = document.terrain();
        const auto cell = this->cellAt(terrain, polygonPoint);
        if (!cell || terrain.tileIndexes.empty()) {
            return std::nullopt;
        }
        const auto tile =
            terrain.tileIndexes.at(std::size_t(cell->at(1)) * std::size_t(terrain.width) + std::size_t(cell->at(0))) >>
            2;
        for (const auto& textureClass: terrain.textureClasses) {
            if (textureClass.firstTile >= 0 && tile >= textureClass.firstTile &&
                tile < textureClass.firstTile + textureClass.numTiles) {
                return textureClass.name;
            }
        }
        return std::nullopt;
    }
}
