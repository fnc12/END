#include "terrain/terrain_encoder.h"

#include <cstring>
#include <vector>

namespace end_editor {

    namespace {
        constexpr std::int32_t blendTileFlag = 0x7ADA0000;  // FLAG_VAL

        // DataChunkOutput's writers: little endian, as the engine writes on every platform it runs on.
        class ChunkDataWriter {
          public:
            explicit ChunkDataWriter(std::string& out) : out(out) {}

            void writeInt(std::int32_t value) {
                this->out.append(reinterpret_cast<const char*>(&value), 4);
            }

            void writeReal(float value) {
                this->out.append(reinterpret_cast<const char*>(&value), 4);
            }

            void writeByte(std::uint8_t value) {
                this->out.push_back(char(value));
            }

            void writeAsciiString(std::string_view text) {
                const auto length = std::uint16_t(text.size());
                this->out.append(reinterpret_cast<const char*>(&length), 2);
                this->out.append(text.data(), length);
            }

            template<class Value>
            void writeArray(const std::vector<Value>& values) {
                this->out.append(reinterpret_cast<const char*>(values.data()), values.size() * sizeof(Value));
            }

          private:
            std::string& out;
        };
    }

    std::string TerrainEncoder::encodeHeightMapData(const MapTerrain& terrain) const {
        std::string out;
        out.reserve(20 + 8 * terrain.boundaries.size() + terrain.heights.size());
        ChunkDataWriter writer(out);
        writer.writeInt(terrain.width);
        writer.writeInt(terrain.height);
        writer.writeInt(terrain.border);
        writer.writeInt(std::int32_t(terrain.boundaries.size()));
        for (const auto& terrainBoundary: terrain.boundaries) {
            writer.writeInt(terrainBoundary.x);
            writer.writeInt(terrainBoundary.y);
        }
        writer.writeInt(std::int32_t(terrain.heights.size()));  // m_dataSize
        writer.writeArray(terrain.heights);
        return out;
    }

    std::string TerrainEncoder::encodeBlendTileData(const MapTerrain& terrain) const {
        // The out-of-range indices the decoder reset go back as the file had them.
        auto blendTileIndexes = terrain.blendTileIndexes;
        auto extraBlendTileIndexes = terrain.extraBlendTileIndexes;
        auto cliffInfoIndexes = terrain.cliffInfoIndexes;
        for (const auto& terrainIndexRepair: terrain.repairedIndexes) {
            switch (terrainIndexRepair.terrainCellLayer) {
                case TerrainCellLayer::blendTile:
                    blendTileIndexes.at(terrainIndexRepair.cell) = terrainIndexRepair.value;
                    break;
                case TerrainCellLayer::extraBlendTile:
                    extraBlendTileIndexes.at(terrainIndexRepair.cell) = terrainIndexRepair.value;
                    break;
                case TerrainCellLayer::cliffInfo:
                    cliffInfoIndexes.at(terrainIndexRepair.cell) = terrainIndexRepair.value;
                    break;
            }
        }
        std::string out;
        out.reserve(4 + 8 * terrain.tileIndexes.size() + terrain.cellCliffState.size() + 4096);
        ChunkDataWriter writer(out);
        writer.writeInt(std::int32_t(terrain.tileIndexes.size()));  // m_dataSize
        writer.writeArray(terrain.tileIndexes);
        writer.writeArray(blendTileIndexes);
        writer.writeArray(extraBlendTileIndexes);
        writer.writeArray(cliffInfoIndexes);
        writer.writeArray(terrain.cellCliffState);  // version 8: rows of (width + 7) / 8 bytes
        writer.writeInt(terrain.bitmapTileCount);
        writer.writeInt(std::int32_t(terrain.blendTiles.size()));
        writer.writeInt(std::int32_t(terrain.cliffInfos.size()));
        writer.writeInt(std::int32_t(terrain.textureClasses.size()));
        for (const auto& textureClass: terrain.textureClasses) {
            writer.writeInt(textureClass.firstTile);
            writer.writeInt(textureClass.numTiles);
            writer.writeInt(textureClass.width);
            writer.writeInt(textureClass.legacy);
            writer.writeAsciiString(textureClass.name);
        }
        writer.writeInt(terrain.edgeTileCount);
        writer.writeInt(std::int32_t(terrain.edgeTextureClasses.size()));
        for (const auto& textureClass: terrain.edgeTextureClasses) {
            writer.writeInt(textureClass.firstTile);
            writer.writeInt(textureClass.numTiles);
            writer.writeInt(textureClass.width);
            writer.writeAsciiString(textureClass.name);
        }
        for (std::size_t index = 1; index < terrain.blendTiles.size(); ++index) {
            const auto& blendTile = terrain.blendTiles.at(index);
            writer.writeInt(blendTile.tile);
            writer.writeByte(blendTile.horizontal);
            writer.writeByte(blendTile.vertical);
            writer.writeByte(blendTile.rightDiagonal);
            writer.writeByte(blendTile.leftDiagonal);
            writer.writeByte(blendTile.inverted);
            writer.writeByte(blendTile.longDiagonal);
            writer.writeInt(blendTile.customEdgeClass);
            writer.writeInt(blendTileFlag);
        }
        for (std::size_t index = 1; index < terrain.cliffInfos.size(); ++index) {
            const auto& cliffInfo = terrain.cliffInfos.at(index);
            writer.writeInt(cliffInfo.tile);
            for (const auto value: cliffInfo.uv) {
                writer.writeReal(value);
            }
            writer.writeByte(cliffInfo.flip);
            writer.writeByte(cliffInfo.mutant);
        }
        return out;
    }
}
