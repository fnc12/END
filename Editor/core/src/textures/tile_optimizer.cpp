#include "textures/tile_optimizer.h"

#include "textures/texture_atlas_fit.h"
#include "textures/texture_limits.h"
#include "textures/texture_painter.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // A per-cell index's record, its tile replaced by the class it is of.
        struct ClassBlendTile {
            MapBlendTile mapBlendTile;
            std::int32_t textureClass = 0;
        };
    }

    bool TileOptimizer::optimize(MapTerrain& terrain,
                                 const std::vector<GlobalTextureClass>& globalTextureClasses) const {
        if (terrain.textureClasses.empty() || terrain.blendTileVersion == 0) {
            return false;
        }
        auto work = terrain;
        const auto oldClasses = work.textureClasses;
        const auto cells = work.tileIndexes.size();
        // Every tile index as its class.
        std::vector<std::int32_t> cellClasses(cells, 0);
        std::vector<ClassBlendTile> blendClasses(work.blendTiles.size());
        {
            const TexturePainter texturePainter(work, true);
            const auto classOf = [&](std::int32_t tileIndex) {
                return std::max(texturePainter.textureClassOfTile(tileIndex), 0);
            };
            for (std::size_t cell = 0; cell < cells; ++cell) {
                cellClasses.at(cell) = classOf(work.tileIndexes.at(cell));
            }
            for (std::size_t blend = 1; blend < work.blendTiles.size(); ++blend) {
                blendClasses.at(blend) =
                    ClassBlendTile{work.blendTiles.at(blend), classOf(work.blendTiles.at(blend).tile)};
            }
        }
        // The cliff infos: their class and the tile's place in it.
        std::vector<std::int32_t> cliffClasses(work.cliffInfos.size(), -1);
        std::vector<std::int32_t> cliffOffsets(work.cliffInfos.size(), 0);
        {
            const TexturePainter texturePainter(work, true);
            for (std::size_t cliff = 1; cliff < work.cliffInfos.size(); ++cliff) {
                const auto tileIndex = work.cliffInfos.at(cliff).tile;
                const auto textureClass = texturePainter.textureClassOfTile(tileIndex);
                if (textureClass >= 0) {
                    cliffClasses.at(cliff) = textureClass;
                    cliffOffsets.at(cliff) = tileIndex - oldClasses.at(std::size_t(textureClass)).firstTile * 4;
                }
            }
        }

        // Every class and blend tile released.
        work.textureClasses.clear();
        work.bitmapTileCount = 0;
        work.blendTiles.assign(1, MapBlendTile{});
        std::vector<std::int32_t> newClasses(oldClasses.size(), -1);
        bool overLimit = false;
        const auto newClass = [&](std::int32_t oldClass) {
            auto& position = newClasses.at(std::size_t(oldClass));
            if (position >= 0) {
                return position;
            }
            const auto& oldTextureClass = oldClasses.at(std::size_t(oldClass));
            MapTextureClass mapTextureClass{work.bitmapTileCount,
                                            oldTextureClass.numTiles,
                                            oldTextureClass.width,
                                            0,
                                            oldTextureClass.name};
            const auto global = std::find_if(globalTextureClasses.begin(),
                                             globalTextureClasses.end(),
                                             [&](const GlobalTextureClass& globalTextureClass) {
                                                 return globalTextureClass.name == oldTextureClass.name;
                                             });
            if (global != globalTextureClasses.end()) {
                mapTextureClass.numTiles = global->numTiles;
                mapTextureClass.width = global->width;
            }
            if (work.bitmapTileCount + mapTextureClass.numTiles > numSourceTiles ||
                std::int32_t(work.textureClasses.size()) >= numTextureClasses) {
                overLimit = true;
            }
            work.bitmapTileCount += mapTextureClass.numTiles;
            work.textureClasses.push_back(std::move(mapTextureClass));
            position = std::int32_t(work.textureClasses.size() - 1);
            return position;
        };

        TexturePainter texturePainter(work, true);
        for (std::int32_t x = 0; x < work.width; ++x) {
            for (std::int32_t y = 0; y < work.height; ++y) {
                const auto cell = std::size_t(y) * std::size_t(work.width) + std::size_t(x);
                const auto tileIndex = texturePainter.tileIndexForClass(x, y, newClass(cellClasses.at(cell)));
                work.tileIndexes.at(cell) = std::int16_t(tileIndex);

                // The blend descriptions again, without redundant ones.
                const auto blend = work.blendTileIndexes.at(cell);
                const auto extraBlend = work.extraBlendTileIndexes.at(cell);
                std::int32_t newBlend = 0;
                if (blend != 0) {
                    auto classBlendTile = blendClasses.at(std::size_t(blend));
                    // A flip forced by a 3-way blend goes when there is no 3-way blend.
                    if (!extraBlend) {
                        classBlendTile.mapBlendTile.inverted &= std::uint8_t(~flippedMask);
                    }
                    classBlendTile.mapBlendTile.tile =
                        texturePainter.tileIndexForClass(x, y, newClass(classBlendTile.textureClass));
                    // A texture blending into itself: no blend.
                    if (classBlendTile.mapBlendTile.tile != tileIndex) {
                        newBlend = std::max(texturePainter.findOrCreateBlendTile(classBlendTile.mapBlendTile), 0);
                    }
                }
                work.blendTileIndexes.at(cell) = std::int16_t(newBlend);

                std::int32_t newExtraBlend = 0;
                if (extraBlend != 0) {
                    auto classBlendTile = blendClasses.at(std::size_t(extraBlend));
                    classBlendTile.mapBlendTile.tile =
                        texturePainter.tileIndexForClass(x, y, newClass(classBlendTile.textureClass));
                    // A 3-way blend only over a blend, and not of the cell's tile or of its blend's.
                    if (newBlend != 0 && classBlendTile.mapBlendTile.tile != tileIndex &&
                        work.blendTiles.at(std::size_t(newBlend)).tile != classBlendTile.mapBlendTile.tile) {
                        newExtraBlend = std::max(texturePainter.findOrCreateBlendTile(classBlendTile.mapBlendTile), 0);
                    }
                }
                work.extraBlendTileIndexes.at(cell) = std::int16_t(newExtraBlend);
            }
        }
        for (std::size_t cliff = 1; cliff < work.cliffInfos.size(); ++cliff) {
            const auto oldClass = cliffClasses.at(cliff);
            if (oldClass >= 0 && newClasses.at(std::size_t(oldClass)) >= 0) {
                const auto& textureClass = work.textureClasses.at(std::size_t(newClasses.at(std::size_t(oldClass))));
                work.cliffInfos.at(cliff).tile = textureClass.firstTile * 4 + cliffOffsets.at(cliff);
            }
        }
        if (overLimit || texturePainter.blendTilesFull() || !TextureAtlasFit().fits(work.textureClasses)) {
            return false;
        }
        // Every blend and extra blend index was written: their repairs are gone (the cliff infos' stay).
        std::erase_if(work.repairedIndexes, [](const TerrainIndexRepair& terrainIndexRepair) {
            return terrainIndexRepair.terrainCellLayer != TerrainCellLayer::cliffInfo;
        });
        terrain = std::move(work);
        return true;
    }
}
