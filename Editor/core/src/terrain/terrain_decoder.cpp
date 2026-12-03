#include "terrain/terrain_decoder.h"

#include "terrain/cliff_rule.h"

#include <algorithm>
#include <cstring>

namespace end_editor {

    namespace {
        constexpr std::int32_t maxMapDimension = 8192;  // MAX_MAP_DIMENSION (MapReaderWriterInfo.h)
        constexpr std::int32_t maxMapArea = 4096 * 4096;  // MAX_MAP_AREA
        constexpr std::int32_t blendTileFlag = 0x7ADA0000;  // FLAG_VAL, ends every blend tile record

        std::vector<std::int16_t> readShorts(DataChunkReader& file, std::size_t count) {
            const auto bytes = file.readBytes(count * 2);
            std::vector<std::int16_t> result(count);
            std::memcpy(result.data(), bytes.data(), bytes.size());
            return result;
        }

        std::vector<std::uint8_t> readUnsignedBytes(DataChunkReader& file, std::size_t count) {
            const auto bytes = file.readBytes(count);
            return std::vector<std::uint8_t>(bytes.begin(), bytes.end());
        }
    }

    void TerrainDecoder::decodeHeightMapData(DataChunkReader& file, std::uint16_t version, MapTerrain& terrain) const {
        terrain.heightMapVersion = version;
        terrain.width = file.readInt();
        terrain.height = file.readInt();
        terrain.border = version >= 3 ? file.readInt() : 0;
        // isValidTotalMapSize.
        if (terrain.width <= 0 || terrain.height <= 0 || terrain.width > maxMapDimension ||
            terrain.height > maxMapDimension || terrain.width * terrain.height > maxMapArea || terrain.border < 0 ||
            terrain.border > (terrain.width - 1) / 2 || terrain.border > (terrain.height - 1) / 2) {
            throw ChunkError("implausible map size");
        }
        terrain.boundaries.clear();
        if (version >= 4) {
            const auto count = file.readInt();
            if (count < 0 || std::size_t(count) * 8 > file.left()) {
                throw ChunkError("implausible boundary count");
            }
            terrain.boundaries.reserve(std::size_t(count));
            for (std::int32_t index = 0; index < count; ++index) {
                const auto x = file.readInt();
                const auto y = file.readInt();
                terrain.boundaries.push_back(TerrainBoundary{x, y});
            }
        } else {
            terrain.boundaries.push_back(
                TerrainBoundary{terrain.width - 2 * terrain.border, terrain.height - 2 * terrain.border});
        }
        const auto size = file.readInt();
        if (size != terrain.width * terrain.height) {
            throw ChunkError("height data size does not match the map size");
        }
        terrain.heights = readUnsignedBytes(file, std::size_t(size));
        if (version == 1) {  // cells of 5 units: keep every second sample (ParseSizeOnly)
            const auto newWidth = (terrain.width + 1) / 2;
            const auto newHeight = (terrain.height + 1) / 2;
            std::vector<std::uint8_t> halved(std::size_t(newWidth * newHeight));
            for (std::int32_t y = 0; y < newHeight; ++y) {
                for (std::int32_t x = 0; x < newWidth; ++x) {
                    halved.at(std::size_t(y * newWidth + x)) =
                        terrain.heights.at(std::size_t(2 * y * terrain.width + 2 * x));
                }
            }
            terrain.heights = std::move(halved);
            terrain.width = newWidth;
            terrain.height = newHeight;
        }
    }

    void TerrainDecoder::decodeBlendTileData(DataChunkReader& file,
                                             std::uint16_t version,
                                             MapTerrain& terrain,
                                             std::vector<std::string>& warnings) const {
        const auto size = file.readInt();
        if (terrain.heights.empty() || size != terrain.width * terrain.height) {
            throw ChunkError("tile data size does not match the height map");
        }
        const auto count = std::size_t(size);
        terrain.blendTileVersion = version;
        terrain.tileIndexes = readShorts(file, count);
        terrain.blendTileIndexes = readShorts(file, count);
        terrain.extraBlendTileIndexes = version >= 6 ? readShorts(file, count) : std::vector<std::int16_t>(count, 0);
        terrain.cliffInfoIndexes = version >= 5 ? readShorts(file, count) : std::vector<std::int16_t>(count, 0);
        const CliffRule cliffRule;
        const auto rowBytes = std::size_t(cliffRule.rowBytes(terrain));
        terrain.cellCliffState.assign(rowBytes * std::size_t(terrain.height), 0);
        if (version >= 8) {
            terrain.cellCliffState = readUnsignedBytes(file, rowBytes * std::size_t(terrain.height));
        } else if (version == 7) {
            // "previous incorrect length that got used to save the file": rows of (width + 1) / 8 bytes,
            // copied to the start of the engine's longer rows.
            const auto fileRowBytes = std::size_t((terrain.width + 1) / 8);
            const auto bits = file.readBytes(fileRowBytes * std::size_t(terrain.height));
            for (std::size_t row = 0; row < std::size_t(terrain.height); ++row) {
                std::copy_n(bits.begin() + std::ptrdiff_t(row * fileRowBytes),
                            fileRowBytes,
                            terrain.cellCliffState.begin() + std::ptrdiff_t(row * rowBytes));
            }
            // "Version 7 files have no bits for the last cells of a row, so they are computed from the
            // heights" (the engine without RETAIL_COMPATIBLE_CRC, which this game is).
            const auto retailRowCells = 8 * ((terrain.width + 1) / 8);
            for (std::int32_t y = 0; y < terrain.height - 1; ++y) {
                for (std::int32_t x = retailRowCells; x < terrain.width - 1; ++x) {
                    cliffRule.setCellCliffFlagFromHeights(terrain, x, y);
                }
            }
        } else {
            cliffRule.initCliffFlagsFromHeights(terrain);
        }
        terrain.bitmapTileCount = file.readInt();
        const auto blendTileCount = file.readInt();
        const auto cliffInfoCount = version >= 5 ? file.readInt() : 1;
        const auto classCount = file.readInt();
        if (blendTileCount < 0 || blendTileCount > 100000 || cliffInfoCount < 0 || cliffInfoCount > 100000 ||
            classCount < 0 || classCount > 1000) {
            throw ChunkError("implausible tile counts");
        }
        terrain.textureClasses.clear();
        for (std::int32_t index = 0; index < classCount; ++index) {
            MapTextureClass textureClass;
            textureClass.firstTile = file.readInt();
            textureClass.numTiles = file.readInt();
            textureClass.width = file.readInt();
            textureClass.legacy = file.readInt();
            textureClass.name = file.readAsciiString();
            terrain.textureClasses.push_back(std::move(textureClass));
        }
        terrain.edgeTileCount = 0;
        terrain.edgeTextureClasses.clear();
        if (version >= 4) {
            terrain.edgeTileCount = file.readInt();
            const auto edgeClassCount = file.readInt();
            if (edgeClassCount < 0 || edgeClassCount > 1000) {
                throw ChunkError("implausible edge class count");
            }
            for (std::int32_t index = 0; index < edgeClassCount; ++index) {
                MapTextureClass textureClass;
                textureClass.firstTile = file.readInt();
                textureClass.numTiles = file.readInt();
                textureClass.width = file.readInt();
                textureClass.name = file.readAsciiString();
                terrain.edgeTextureClasses.push_back(std::move(textureClass));
            }
        }
        // [0] is the engine's unused first record (or its default cliff info); a count of 0, which some
        // shipped maps have, leaves the table empty so it is written back as 0.
        terrain.blendTiles.assign(std::size_t(std::min(blendTileCount, 1)), MapBlendTile{});
        for (std::int32_t index = 1; index < blendTileCount; ++index) {
            MapBlendTile blendTile;
            blendTile.tile = file.readInt();
            blendTile.horizontal = file.readByte();
            blendTile.vertical = file.readByte();
            blendTile.rightDiagonal = file.readByte();
            blendTile.leftDiagonal = file.readByte();
            blendTile.inverted = file.readByte();
            blendTile.longDiagonal = version >= 3 ? file.readByte() : 0;
            blendTile.customEdgeClass = version >= 4 ? file.readInt() : -1;
            if (file.readInt() != blendTileFlag) {
                throw ChunkError("blend tile " + std::to_string(index) + " has no end marker");
            }
            terrain.blendTiles.push_back(blendTile);
        }
        terrain.cliffInfos.assign(std::size_t(std::min(cliffInfoCount, 1)), MapCliffInfo{});
        if (version >= 5) {
            for (std::int32_t index = 1; index < cliffInfoCount; ++index) {
                MapCliffInfo cliffInfo;
                cliffInfo.tile = file.readInt();
                for (auto& value: cliffInfo.uv) {
                    value = file.readReal();
                }
                cliffInfo.flip = file.readByte();
                cliffInfo.mutant = file.readByte();
                terrain.cliffInfos.push_back(cliffInfo);
            }
        }
        // "patch bad maps": out-of-range indices become "none" (some shipped maps have them).
        terrain.repairedIndexes.clear();
        const auto repair =
            [&](std::vector<std::int16_t>& indexes, std::size_t limit, TerrainCellLayer terrainCellLayer) {
                for (std::size_t cell = 0; cell < indexes.size(); ++cell) {
                    auto& value = indexes.at(cell);
                    // 0 stays 0 (a table of no records makes every index "out of range", 0 included).
                    if (value != 0 && (value < 0 || std::size_t(value) >= limit)) {
                        terrain.repairedIndexes.push_back(TerrainIndexRepair{terrainCellLayer, cell, value});
                        value = 0;
                    }
                }
            };
        repair(terrain.cliffInfoIndexes, terrain.cliffInfos.size(), TerrainCellLayer::cliffInfo);
        repair(terrain.blendTileIndexes, terrain.blendTiles.size(), TerrainCellLayer::blendTile);
        repair(terrain.extraBlendTileIndexes, terrain.blendTiles.size(), TerrainCellLayer::extraBlendTile);
        if (!terrain.repairedIndexes.empty()) {
            warnings.push_back("BlendTileData: " + std::to_string(terrain.repairedIndexes.size()) +
                               " blend or cliff indices out of range");
        }
    }
}
