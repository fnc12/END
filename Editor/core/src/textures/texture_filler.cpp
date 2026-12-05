#include "textures/texture_filler.h"

#include "textures/texture_class_allocator.h"
#include "textures/texture_painter.h"
#include "textures/tile_optimizer.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // A cell of the flood's work list (WorldBuilder's CProcessNode).
        struct FillNode {
            std::int32_t x = 0;
            std::int32_t y = 0;
        };
    }

    TextureFillResult TextureFiller::fill(MapTerrain& terrain,
                                          std::int32_t x,
                                          std::int32_t y,
                                          const GlobalTextureClass& globalTextureClass,
                                          bool replace,
                                          bool use3WayTerrainBlends,
                                          const std::vector<GlobalTextureClass>& globalTextureClasses,
                                          std::optional<TextureLimit>& textureLimit) const {
        if (terrain.blendTileVersion == 0 || x < 0 || y < 0 || x >= terrain.width || y >= terrain.height) {
            return TextureFillResult::noTexture;
        }
        const TextureClassAllocator textureClassAllocator;
        TexturePainter texturePainter(terrain, use3WayTerrainBlends);
        const auto currentClass = texturePainter.textureClass(x, y, true);
        if (currentClass < 0) {
            return TextureFillResult::noTexture;
        }
        const auto existing = textureClassAllocator.find(terrain, globalTextureClass.name);
        if (existing == currentClass) {
            return TextureFillResult::sameTexture;  // filled with this texture already
        }
        const auto limit = textureClassAllocator.check(terrain, globalTextureClass);
        if (limit && !replace) {
            // WorldBuilder asks whether to replace the old class on the whole map instead.
            textureLimit = limit;
            return TextureFillResult::limit;
        }
        if (existing < 0 && replace) {
            // The class itself swapped, when the new one has no more tiles than the old one.
            auto& oldTextureClass = terrain.textureClasses.at(std::size_t(currentClass));
            auto oldTiles = oldTextureClass.numTiles;
            if (const auto global = std::find_if(globalTextureClasses.begin(),
                                                 globalTextureClasses.end(),
                                                 [&](const GlobalTextureClass& known) {
                                                     return known.name == oldTextureClass.name;
                                                 });
                global != globalTextureClasses.end()) {
                oldTiles = global->numTiles;
            }
            if (globalTextureClass.numTiles <= oldTiles) {
                // The tiles keep their numbers (numTiles stays) until optimizeTiles counts them again.
                oldTextureClass.width = globalTextureClass.width;
                oldTextureClass.name = globalTextureClass.name;
                TileOptimizer().optimize(terrain, globalTextureClasses);
                return TextureFillResult::filled;
            }
            return TextureFillResult::swapTooLarge;
        }
        const auto newClass = textureClassAllocator.allocate(terrain, globalTextureClass, textureLimit);
        if (!newClass) {
            return TextureFillResult::limit;
        }
        texturePainter.refreshClasses();
        // A blend of the old class on a cell: of the new class.
        const auto retarget = [&](std::int32_t i, std::int32_t j) {
            const auto cell = std::size_t(j) * std::size_t(terrain.width) + std::size_t(i);
            const auto blend = terrain.blendTileIndexes.at(cell);
            if (blend == 0) {
                return;  // no blend
            }
            auto blendInfo = terrain.blendTiles.at(std::size_t(blend));
            if (currentClass == texturePainter.textureClassOfTile(blendInfo.tile)) {
                blendInfo.tile = texturePainter.tileIndexForClass(i, j, *newClass);
                if (const auto newBlend = texturePainter.findOrCreateBlendTile(blendInfo); newBlend >= 0) {
                    texturePainter.setBlendTileIndex(cell, newBlend);
                    texturePainter.setCliffInfoIndex(cell, 0);
                }
            }
        };
        // The cell takes the new class and keeps its blend; its cliff stretching goes.
        const auto paint = [&](std::int32_t i, std::int32_t j) {
            const auto cell = std::size_t(j) * std::size_t(terrain.width) + std::size_t(i);
            const auto blend = terrain.blendTileIndexes.at(cell);
            texturePainter.setTileIndex(i, j, *newClass);
            texturePainter.setBlendTileIndex(cell, blend);
            texturePainter.setCliffInfoIndex(cell, 0);  // a new texture: no cliff adjustment
        };
        if (replace) {
            for (std::int32_t i = 0; i < terrain.width; ++i) {
                for (std::int32_t j = 0; j < terrain.height; ++j) {
                    if (currentClass == texturePainter.textureClass(i, j, true)) {
                        paint(i, j);
                    } else {
                        retarget(i, j);
                    }
                }
            }
            if (texturePainter.blendTilesFull()) {
                textureLimit = TextureLimit::blendTiles;
                return TextureFillResult::limit;
            }
            return TextureFillResult::filled;
        }
        std::vector<FillNode> nodesToProcess;
        nodesToProcess.push_back(FillNode{x, y});
        while (!nodesToProcess.empty()) {
            const auto node = nodesToProcess.back();
            nodesToProcess.pop_back();
            paint(node.x, node.y);
            // WorldBuilder's bounds leave out the last column and row of the arrays (no cells there).
            for (auto i = node.x - 1; i < node.x + 2; ++i) {
                if (i < 0 || i >= terrain.width - 1) {
                    continue;
                }
                for (auto j = node.y - 1; j < node.y + 2; ++j) {
                    if (j < 0 || j >= terrain.height - 1) {
                        continue;
                    }
                    if (currentClass != texturePainter.textureClass(i, j, true)) {
                        retarget(i, j);
                        continue;
                    }
                    if (i != node.x && j != node.y) {
                        continue;  // skip corners
                    }
                    nodesToProcess.push_back(FillNode{i, j});
                }
            }
        }
        if (texturePainter.blendTilesFull()) {
            textureLimit = TextureLimit::blendTiles;
            return TextureFillResult::limit;
        }
        return TextureFillResult::filled;
    }
}
