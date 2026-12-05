#include "textures/texture_painter.h"

#include "textures/cliff_texture_mapper.h"
#include "textures/texture_limits.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // A cell of autoBlendOut's work lists (WorldBuilder's CProcessNode).
        struct ProcessNode {
            std::int32_t x = 0;
            std::int32_t y = 0;
        };
    }

    TexturePainter::TexturePainter(MapTerrain& terrain, bool use3WayTerrainBlends) :
        terrain(terrain), use3WayTerrainBlends(use3WayTerrainBlends) {
        this->refreshClasses();
    }

    void TexturePainter::refreshClasses() {
        const auto& textureClasses = this->terrain.textureClasses;
        std::int32_t tiles = std::max(this->terrain.bitmapTileCount, 0);
        for (const auto& textureClass: textureClasses) {
            tiles = std::max(tiles, textureClass.firstTile + textureClass.numTiles);
        }
        this->tileClasses.assign(std::size_t(tiles), -1);
        for (std::size_t position = 0; position < textureClasses.size(); ++position) {
            const auto& textureClass = textureClasses.at(position);
            if (textureClass.firstTile < 0) {
                continue;
            }
            // The first class of the same name stands for it (WorldBuilder: one global class per name).
            std::int32_t canonical = std::int32_t(position);
            for (std::size_t other = 0; other < position; ++other) {
                if (textureClasses.at(other).name == textureClass.name) {
                    canonical = std::int32_t(other);
                    break;
                }
            }
            for (std::int32_t tile = textureClass.firstTile; tile < textureClass.firstTile + textureClass.numTiles;
                 ++tile) {
                auto& tileClass = this->tileClasses.at(std::size_t(tile));
                if (tileClass < 0) {
                    tileClass = canonical;
                }
            }
        }
    }

    std::size_t TexturePainter::cellOf(std::int32_t x, std::int32_t y) const {
        return std::size_t(y) * std::size_t(this->terrain.width) + std::size_t(x);
    }

    std::int32_t TexturePainter::textureClassOfTile(std::int32_t tileIndex) const {
        const auto tile = tileIndex >> 2;
        if (tile < 0 || std::size_t(tile) >= this->tileClasses.size()) {
            return -1;
        }
        return this->tileClasses.at(std::size_t(tile));
    }

    std::int32_t TexturePainter::textureClass(std::int32_t x, std::int32_t y, bool baseClass) const {
        if (x < 0 || y < 0 || x >= this->terrain.width || y >= this->terrain.height) {
            return -1;
        }
        const auto cell = this->cellOf(x, y);
        if (!baseClass &&
            (this->terrain.blendTileIndexes.at(cell) != 0 || this->terrain.extraBlendTileIndexes.at(cell) != 0)) {
            return -1;  // blended, so not of the original class
        }
        return this->textureClassOfTile(this->terrain.tileIndexes.at(cell));
    }

    std::int32_t TexturePainter::tileIndexForClass(std::int32_t x, std::int32_t y, std::int32_t textureClass) const {
        if (textureClass < 0 || std::size_t(textureClass) >= this->terrain.textureClasses.size()) {
            return 0;
        }
        const auto& mapTextureClass = this->terrain.textureClasses.at(std::size_t(textureClass));
        if (mapTextureClass.firstTile < 0) {
            return 0;
        }
        const auto width = std::max(mapTextureClass.width, 1);
        auto tileIndex = mapTextureClass.firstTile + (x / 2) % width + width * ((y / 2) % width);
        // There are 4 quarters (subcells) in a tile.
        tileIndex = tileIndex << 2;
        tileIndex += 2 * (y & 1);
        tileIndex += x & 1;
        return tileIndex;
    }

    void TexturePainter::dropRepair(TerrainCellLayer terrainCellLayer, std::size_t cell) {
        auto& repairedIndexes = this->terrain.repairedIndexes;
        if (repairedIndexes.empty()) {
            return;
        }
        std::erase_if(repairedIndexes, [&](const TerrainIndexRepair& terrainIndexRepair) {
            return terrainIndexRepair.terrainCellLayer == terrainCellLayer && terrainIndexRepair.cell == cell;
        });
    }

    void TexturePainter::setBlendTileIndex(std::size_t cell, std::int32_t value) {
        this->terrain.blendTileIndexes.at(cell) = std::int16_t(value);
        this->dropRepair(TerrainCellLayer::blendTile, cell);
    }

    void TexturePainter::setExtraBlendTileIndex(std::size_t cell, std::int32_t value) {
        this->terrain.extraBlendTileIndexes.at(cell) = std::int16_t(value);
        this->dropRepair(TerrainCellLayer::extraBlendTile, cell);
    }

    void TexturePainter::setCliffInfoIndex(std::size_t cell, std::int32_t value) {
        this->terrain.cliffInfoIndexes.at(cell) = std::int16_t(value);
        this->dropRepair(TerrainCellLayer::cliffInfo, cell);
    }

    void TexturePainter::setTileIndex(std::int32_t x, std::int32_t y, std::int32_t textureClass) {
        if (x < 0 || y < 0 || x >= this->terrain.width || y >= this->terrain.height) {
            return;
        }
        const auto cell = this->cellOf(x, y);
        this->terrain.tileIndexes.at(cell) = std::int16_t(this->tileIndexForClass(x, y, textureClass));
        this->setBlendTileIndex(cell, 0);  // opaque
        this->setExtraBlendTileIndex(cell, 0);
        this->setCliffInfoIndex(cell, 0);
    }

    void TexturePainter::setSingleTileIndex(std::int32_t x, std::int32_t y, std::int32_t textureClass) {
        this->setTileIndex(x, y, textureClass);
        CliffTextureMapper(this->terrain, *this).updateFlatCell(x, y, textureClass, {});
    }

    void
    TexturePainter::neighbors(std::int32_t x, std::int32_t y, std::int32_t textureClass, int& sides, int& total) const {
        sides = 0;
        total = 0;
        for (auto i = x - 1; i < x + 2; ++i) {
            for (auto j = y - 1; j < y + 2; ++j) {
                if (i == x && j == y) {
                    continue;  // don't count self
                }
                // Clamped to the edge, so that cells on the edge have 8 neighbours too.
                const auto clampedX = std::clamp(i, 0, this->terrain.width - 1);
                const auto clampedY = std::clamp(j, 0, this->terrain.height - 1);
                if (this->textureClass(clampedX, clampedY, false) == textureClass) {
                    ++total;
                    if (i == x || j == y) {
                        ++sides;
                    }
                }
            }
        }
    }

    std::int32_t TexturePainter::findOrCreateBlendTile(const MapBlendTile& mapBlendTile) {
        const auto tile = mapBlendTile.tile >> 2;
        if (tile < 0 || tile >= this->terrain.bitmapTileCount) {
            return -1;  // no source tile
        }
        auto& blendTiles = this->terrain.blendTiles;
        // Make a quick scan through the blended tiles, and see if there is this one already.
        for (std::size_t k = 1; k < blendTiles.size(); ++k) {
            const auto& known = blendTiles.at(k);
            if (known.tile == mapBlendTile.tile && known.horizontal == mapBlendTile.horizontal &&
                known.vertical == mapBlendTile.vertical && known.rightDiagonal == mapBlendTile.rightDiagonal &&
                known.leftDiagonal == mapBlendTile.leftDiagonal && known.longDiagonal == mapBlendTile.longDiagonal &&
                known.inverted == mapBlendTile.inverted && known.customEdgeClass == mapBlendTile.customEdgeClass) {
                return std::int32_t(k);
            }
        }
        if (blendTiles.empty()) {
            // A map that says it has no blend tiles: slot 0 is "none" (m_numBlendedTiles starts at 1).
            blendTiles.emplace_back();
        }
        if (std::int32_t(blendTiles.size()) >= numBlendTiles) {
            this->tooManyBlendTiles = true;
            return -1;  // out of new tiles
        }
        blendTiles.push_back(mapBlendTile);
        return std::int32_t(blendTiles.size() - 1);
    }

    void TexturePainter::blendSpecificTiles(std::int32_t x,
                                            std::int32_t y,
                                            std::int32_t sourceX,
                                            std::int32_t sourceY,
                                            std::int32_t currentTileIndex,
                                            std::int32_t blendTileIndex,
                                            bool longDiagonal) {
        MapBlendTile blendInfo;
        blendInfo.tile = blendTileIndex;  // the tile that will blend over the cell's tile
        blendInfo.longDiagonal = longDiagonal;
        blendInfo.customEdgeClass = -1;

        // A blend already on the cell: its flip, so a third layer of another flip does not z-fight over it.
        bool baseNeedsFlip = false;
        bool baseIsDiagonal = false;
        const auto cell = this->cellOf(x, y);
        std::optional<MapBlendTile> baseBlendInfo;
        if (this->use3WayTerrainBlends && this->terrain.blendTileIndexes.at(cell) != 0) {
            baseBlendInfo = this->terrain.blendTiles.at(std::size_t(this->terrain.blendTileIndexes.at(cell)));
            baseIsDiagonal = baseBlendInfo->rightDiagonal || baseBlendInfo->leftDiagonal;
            if (baseBlendInfo->rightDiagonal && !baseBlendInfo->inverted) {
                baseNeedsFlip = true;
            } else if (baseBlendInfo->leftDiagonal && baseBlendInfo->inverted) {
                baseNeedsFlip = true;
            }
        }

        bool flipped = false;
        if (sourceY == y) {
            // Same row: a horizontal blend, from opaque at the source's side.
            blendInfo.horizontal = 1;
            blendInfo.inverted = sourceX < x ? 1 : 0;
            if (baseBlendInfo && baseNeedsFlip) {
                blendInfo.inverted |= flippedMask;
            }
        } else if (sourceX == x) {
            blendInfo.vertical = 1;  // same column: a vertical blend
            blendInfo.inverted = sourceY < y ? 1 : 0;
            if (baseBlendInfo && baseNeedsFlip) {
                blendInfo.inverted |= flippedMask;
            }
        } else {
            // Diagonal blends.
            if (sourceX > x) {
                blendInfo.rightDiagonal = 1;
            } else {
                blendInfo.leftDiagonal = 1;
            }
            blendInfo.inverted = sourceY < y ? 1 : 0;
            blendInfo.longDiagonal = longDiagonal;
            if (longDiagonal) {
                // Flip it.
                blendInfo.inverted = !blendInfo.inverted;
                blendInfo.rightDiagonal = !blendInfo.rightDiagonal;
                blendInfo.leftDiagonal = !blendInfo.leftDiagonal;
            }
            if (blendInfo.rightDiagonal && !blendInfo.inverted) {
                flipped = true;
            } else if (blendInfo.leftDiagonal && blendInfo.inverted) {
                flipped = true;
            }
            // In a third layer it must match the base layer's flip, which cannot change.
            if (baseBlendInfo && baseIsDiagonal && baseNeedsFlip != flipped) {
                return;
            }
        }

        // A flat cell next to stretched cliff cells of the blend's class joins them
        // (updateFlatCellForAdjacentCliffs, before the checks below as in WorldBuilder).
        CliffTextureMapper(this->terrain, *this).updateFlatCell(x, y, this->textureClassOfTile(blendTileIndex), {});

        // The base blend does the same already.
        if (baseBlendInfo && baseBlendInfo->tile == blendTileIndex) {
            return;
        }

        const auto newIndex = this->findOrCreateBlendTile(blendInfo);
        if (newIndex < 0) {
            return;
        }
        this->terrain.tileIndexes.at(cell) = std::int16_t(currentTileIndex);
        if (this->use3WayTerrainBlends && this->terrain.blendTileIndexes.at(cell) != 0) {
            // The cell has a blend already: the new one goes into the extra layer.
            this->setExtraBlendTileIndex(cell, newIndex);
            // The base layer flips with the extra one; only horizontal and vertical bases work either way.
            if (flipped && !baseIsDiagonal) {
                // A new record, so the other cells using the base one stay as they are.
                auto flippedBlendInfo =
                    this->terrain.blendTiles.at(std::size_t(this->terrain.blendTileIndexes.at(cell)));
                flippedBlendInfo.inverted |= flippedMask;
                const auto flippedIndex = this->findOrCreateBlendTile(flippedBlendInfo);
                if (flippedIndex >= 0) {
                    this->setBlendTileIndex(cell, flippedIndex);
                }
            }
        } else {
            this->setBlendTileIndex(cell, newIndex);
        }
    }

    void TexturePainter::blendTile(std::int32_t x, std::int32_t y, std::int32_t sourceX, std::int32_t sourceY) {
        auto blendTileIndex = std::int32_t(this->terrain.tileIndexes.at(this->cellOf(sourceX, sourceY)));
        const auto cell = this->cellOf(x, y);
        const auto currentTileIndex = std::int32_t(this->terrain.tileIndexes.at(cell));
        const auto textureClass = this->textureClass(sourceX, sourceY, false);
        if (textureClass >= 0) {
            // The tile that would be here if the source's texture went on.
            blendTileIndex = this->tileIndexForClass(x, y, textureClass);
        }
        if (currentTileIndex == blendTileIndex) {
            // The cell continues the source's texture already: no blend.
            this->terrain.tileIndexes.at(cell) = std::int16_t(blendTileIndex);
            this->setBlendTileIndex(cell, 0);
            this->setExtraBlendTileIndex(cell, 0);
            return;
        }
        this->blendSpecificTiles(x, y, sourceX, sourceY, currentTileIndex, blendTileIndex, false);
    }

    void TexturePainter::blendToThisClass(std::int32_t x, std::int32_t y, std::int32_t textureClass) {
        int sides = 0;
        int total = 0;
        this->neighbors(x, y, textureClass, sides, total);
        if (total < 1) {
            return;
        }
        const auto width = this->terrain.width;
        const auto height = this->terrain.height;
        if (sides == 0) {
            // A corner blend.
            for (auto i = x - 1; i < x + 2; ++i) {
                if (i < 0 || i >= width) {
                    continue;
                }
                for (auto j = y - 1; j < y + 2; ++j) {
                    if (j < 0 || j >= height || (i == x && j == y)) {
                        continue;
                    }
                    if (this->textureClass(i, j, false) == textureClass) {
                        this->blendTile(x, y, i, j);
                        return;
                    }
                }
            }
        } else if (sides == 1) {
            // A side blend.
            for (auto i = x - 1; i < x + 2; ++i) {
                if (i < 0 || i >= width) {
                    continue;
                }
                for (auto j = y - 1; j < y + 2; ++j) {
                    if (i != x && j != y) {
                        continue;  // skip corners
                    }
                    if (j < 0 || j >= height || (i == x && j == y)) {
                        continue;
                    }
                    if (this->textureClass(i, j, false) == textureClass) {
                        this->blendTile(x, y, i, j);
                        return;
                    }
                }
            }
        } else if (sides == 2) {
            // Two sides: a long diagonal blend, on purpose (WorldBuilder's "corner funny blend").
            bool top = false;
            bool bottom = false;
            bool left = false;
            bool right = false;
            for (auto i = x - 1; i < x + 2; ++i) {
                if (i < 0 || i >= width) {
                    continue;
                }
                for (auto j = y - 1; j < y + 2; ++j) {
                    if (i != x && j != y) {
                        continue;  // skip corners
                    }
                    if (j < 0 || j >= height || (i == x && j == y)) {
                        continue;
                    }
                    if (this->textureClass(i, j, false) == textureClass) {
                        if (i == x) {
                            if (j > y) {
                                top = true;
                            } else {
                                bottom = true;
                            }
                        } else if (i < x) {
                            left = true;
                        } else {
                            right = true;
                        }
                    }
                }
            }
            const auto blendTileIndex = this->tileIndexForClass(x, y, textureClass);
            const auto currentTileIndex = std::int32_t(this->terrain.tileIndexes.at(this->cellOf(x, y)));
            auto sourceX = x;
            auto sourceY = y;
            if (top) {
                --sourceY;
            }
            if (bottom) {
                ++sourceY;
            }
            if (left) {
                ++sourceX;
            }
            if (right) {
                --sourceX;
            }
            this->blendSpecificTiles(x, y, sourceX, sourceY, currentTileIndex, blendTileIndex, true);
        }
    }

    void TexturePainter::autoBlendOut(std::int32_t x, std::int32_t y, std::vector<std::uint8_t>& region) {
        const auto currentClass = this->textureClass(x, y, false);
        if (currentClass < 0) {
            return;
        }
        const auto width = this->terrain.width;
        const auto height = this->terrain.height;
        std::vector<std::uint8_t> processed(std::size_t(width) * std::size_t(height), 0);
        // The work lists are stacks, like WorldBuilder's linked lists (a node is pushed at the front).
        std::vector<ProcessNode> nodesToProcess;
        std::vector<ProcessNode> processedNodes;
        nodesToProcess.push_back(ProcessNode{x, y});
        processed.at(this->cellOf(x, y)) = 1;
        // Every cell of the class around (x, y).
        while (!nodesToProcess.empty()) {
            const auto node = nodesToProcess.back();
            nodesToProcess.pop_back();
            if (!region.empty()) {
                region.at(this->cellOf(node.x, node.y)) = 1;
            }
            for (auto i = node.x - 1; i < node.x + 2; ++i) {
                if (i < 0 || i >= width) {
                    continue;
                }
                for (auto j = node.y - 1; j < node.y + 2; ++j) {
                    if (j < 0 || j >= height) {
                        continue;
                    }
                    const auto cell = this->cellOf(i, j);
                    if (processed.at(cell)) {
                        continue;
                    }
                    if (currentClass != this->textureClass(i, j, true)) {
                        // Not of the class: when the class nearly surrounds it, it becomes the class (blended
                        // in from 3 sides it would be gone anyway).
                        int sides = 0;
                        int total = 0;
                        this->neighbors(i, j, currentClass, sides, total);
                        if (sides > 2 || total > 5) {
                            this->terrain.tileIndexes.at(cell) =
                                std::int16_t(this->tileIndexForClass(i, j, currentClass));
                            this->setBlendTileIndex(cell, 0);  // no blend
                        } else {
                            continue;
                        }
                    } else if (this->terrain.blendTileIndexes.at(cell) > 0) {
                        continue;  // blended already
                    }
                    nodesToProcess.push_back(ProcessNode{i, j});
                    processed.at(cell) = 1;
                }
            }
            int sameSides = 0;
            int sameTotal = 0;
            this->neighbors(node.x, node.y, currentClass, sameSides, sameTotal);
            if (sameTotal != 8) {
                // Edges with other textures that need blending.
                processedNodes.push_back(node);
            }
        }

        std::fill(processed.begin(), processed.end(), std::uint8_t(0));
        // The cells next to the region: blended towards it, the last region cell found first.
        for (auto node = processedNodes.rbegin(); node != processedNodes.rend(); ++node) {
            for (auto i = node->x - 1; i < node->x + 2; ++i) {
                if (i < 0 || i >= width) {
                    continue;
                }
                for (auto j = node->y - 1; j < node->y + 2; ++j) {
                    if (j < 0 || j >= height) {
                        continue;
                    }
                    const auto cell = this->cellOf(i, j);
                    if (processed.at(cell)) {
                        continue;
                    }
                    // Blended to the class already.
                    if (const auto blendIndex = this->terrain.blendTileIndexes.at(cell); blendIndex > 0) {
                        if (currentClass ==
                            this->textureClassOfTile(this->terrain.blendTiles.at(std::size_t(blendIndex)).tile)) {
                            continue;
                        }
                    }
                    if (currentClass != this->textureClass(i, j, true)) {
                        this->blendToThisClass(i, j, currentClass);
                    }
                    processed.at(cell) = 1;
                }
            }
        }
    }
}
