#include "map_file.h"

#include "compression.h"
#include "terrain/terrain_decoder.h"

#include <algorithm>
#include <cmath>
#include <cstring>

// The readers follow the engine's: WorldHeightMap.cpp (HeightMapData, BlendTileData, ObjectsList,
// WorldInfo, GlobalLighting), PolygonTrigger.cpp and SidesList.cpp. Version numbers are those of
// MapReaderWriterInfo.h.

namespace end_editor {

    namespace {
        void parseObjects(DataChunkReader& file, MapFile& map) {
            DataChunkReader::Chunk child;
            while (file.openChunk(child)) {
                map.objectChunks.push_back(
                    MapChunkSpan{child.name, child.version, child.start - DataChunkReader::headerBytes, child.end});
                if (child.name == "Object") {
                    MapObject object;
                    object.x = file.readReal();
                    object.y = file.readReal();
                    object.z = file.readReal();
                    if (child.version <= 2) {
                        object.z = 0;
                    }
                    object.angle = file.readReal();
                    object.flags = file.readInt();
                    object.templateName = file.readAsciiString();
                    if (child.version >= 2) {
                        object.properties = file.readDict();
                    }
                    object.chunk = map.objectChunks.size() - 1;
                    if (isPlausibleObjectHeight(object.z)) {
                        map.objects.push_back(std::move(object));
                    }
                }
                file.closeChunk();
            }
        }

        void parsePolygons(DataChunkReader& file, const DataChunkReader::Chunk& chunk, MapFile& map) {
            map.polygonsVersion = std::max<std::uint16_t>(chunk.version, 1);
            auto count = file.readInt();
            while (count-- > 0) {
                MapPolygon polygon;
                polygon.name = file.readAsciiString();
                if (chunk.version >= 4) {
                    polygon.layer = file.readAsciiString();
                }
                polygon.id = file.readInt();
                if (chunk.version >= 2) {
                    polygon.water = file.readByte() != 0;
                }
                if (chunk.version >= 3) {
                    polygon.river = file.readByte() != 0;
                    polygon.riverStart = file.readInt();
                }
                const auto pointCount = file.readInt();
                if (pointCount < 0 || std::size_t(pointCount) * 12 > file.left()) {
                    throw ChunkError("polygon " + polygon.name + " has an implausible point count");
                }
                for (std::int32_t i = 0; i < pointCount; ++i) {
                    const auto x = file.readInt();
                    const auto y = file.readInt();
                    const auto z = file.readInt();
                    polygon.points.push_back({x, y, z});
                }
                if (pointCount >= 2) {  // the engine deletes smaller ones
                    map.polygons.push_back(std::move(polygon));
                }
            }
        }

        void parseSides(DataChunkReader& file, const DataChunkReader::Chunk& chunk, MapFile& map) {
            const auto count = file.readInt();
            if (count < 0 || count > 1000) {
                throw ChunkError("implausible side count");
            }
            for (std::int32_t i = 0; i < count; ++i) {
                MapSide side;
                side.player = file.readDict();
                side.buildListCount = file.readInt();
                for (std::int32_t j = 0; j < side.buildListCount; ++j) {
                    file.readAsciiString();  // building name
                    file.readAsciiString();  // template
                    for (int k = 0; k < 4; ++k) {
                        file.readReal();  // x, y, z, angle
                    }
                    file.readByte();  // initially built
                    file.readInt();  // rebuilds
                    if (chunk.version >= 3) {
                        file.readAsciiString();  // script
                        file.readInt();  // health
                        file.readByte();  // whiner
                        file.readByte();  // unsellable
                        file.readByte();  // repairable
                    }
                }
                if (i < 16) {  // MAX_PLAYER_COUNT
                    map.sides.push_back(std::move(side));
                }
            }
            if (chunk.version >= 2) {
                const auto teamCount = file.readInt();
                if (teamCount < 0 || teamCount > 100000) {
                    throw ChunkError("implausible team count");
                }
                for (std::int32_t i = 0; i < teamCount; ++i) {
                    map.teams.push_back(file.readDict());
                }
            }
            // Then child chunks: the PlayerScriptsList (SidesList::ParseSidesDataChunk registers only it).
            DataChunkReader::Chunk child;
            while (file.openChunk(child)) {
                if (child.name == "PlayerScriptsList" && !map.scripts.present) {
                    parseMapScripts(file, child, map.scripts);
                } else {
                    map.scripts.unknown.push_back(
                        UnknownScriptChunk{child.name, child.version, child.end - child.start});
                }
                file.closeChunk();
            }
        }

        void parseLighting(DataChunkReader& file, const DataChunkReader::Chunk& chunk, MapFile& map) {
            auto& lighting = map.lighting;
            lighting.timeOfDay = file.readInt();
            const auto readLight = [&](MapLight& light) {
                for (auto* values: {&light.ambient, &light.diffuse, &light.direction}) {
                    for (auto& value: *values) {
                        value = file.readReal();
                    }
                }
            };
            for (int i = 0; i < 4; ++i) {
                readLight(lighting.terrain[std::size_t(i)]);
                readLight(lighting.objects[std::size_t(i)]);
                MapLight extra;
                if (chunk.version >= 2) {  // two more object lights
                    readLight(extra);
                    readLight(extra);
                }
                if (chunk.version >= 3) {  // two more terrain lights
                    readLight(extra);
                    readLight(extra);
                }
            }
            if (!file.atEndOfChunk()) {
                lighting.shadowColor = std::uint32_t(file.readInt());
            }
            map.hasLighting = true;
        }
    }

    bool parseMap(std::string_view bytes, MapFile& map, std::string& error) {
        map = MapFile{};
        std::string data;
        if (!decompressGameData(bytes, data, error)) {
            return false;
        }
        const TerrainDecoder terrainDecoder;
        try {
            DataChunkReader file(data);
            map.tableEnd = file.tableEnd();
            map.names = file.nameTable();
            DataChunkReader::Chunk chunk;
            while (file.openChunk(chunk)) {
                map.chunkNames.push_back(chunk.name);
                map.chunks.push_back(
                    MapChunkSpan{chunk.name, chunk.version, chunk.start - DataChunkReader::headerBytes, chunk.end});
                const auto depth = file.depth();
                try {
                    if (chunk.name == "HeightMapData") {
                        terrainDecoder.decodeHeightMapData(file, chunk.version, map.terrain);
                    } else if (chunk.name == "BlendTileData") {
                        terrainDecoder.decodeBlendTileData(file, chunk.version, map.terrain, map.warnings);
                    } else if (chunk.name == "WorldInfo") {
                        map.worldInfo = file.readDict();
                    } else if (chunk.name == "SidesList") {
                        parseSides(file, chunk, map);
                    } else if (chunk.name == "ObjectsList" && map.objectsVersion == 0) {
                        map.objectsVersion = std::max<std::uint16_t>(chunk.version, 1);
                        parseObjects(file, map);
                    } else if (chunk.name == "PolygonTriggers") {
                        parsePolygons(file, chunk, map);
                    } else if (chunk.name == "GlobalLighting") {
                        parseLighting(file, chunk, map);
                    } else if (chunk.name == "WaypointsList") {
                        const auto count = file.readInt();
                        if (count < 0 || std::size_t(count) * 8 > file.left()) {
                            throw ChunkError("implausible waypoint link count");
                        }
                        for (std::int32_t i = 0; i < count; ++i) {
                            const auto from = file.readInt();
                            const auto to = file.readInt();
                            map.waypointLinks.push_back({from, to});
                        }
                    }
                    // Like the engine's "Unexpected data left over" asserts: a reader that stops
                    // early has misread the chunk. SidesList ends with script chunks it skips.
                    const bool known = chunk.name == "HeightMapData" || chunk.name == "BlendTileData" ||
                                       chunk.name == "WorldInfo" || chunk.name == "ObjectsList" ||
                                       chunk.name == "PolygonTriggers" || chunk.name == "GlobalLighting" ||
                                       chunk.name == "WaypointsList";
                    if (known && file.depth() == depth && !file.atEndOfChunk()) {
                        map.warnings.push_back(chunk.name + ": " + std::to_string(file.left()) + " bytes not read");
                    }
                } catch (const ChunkError& chunkError) {
                    map.warnings.push_back(chunk.name + ": " + chunkError.what());
                    if (chunk.name == "HeightMapData") {
                        map.terrain.heights.clear();
                    } else if (chunk.name == "BlendTileData") {
                        map.terrain.blendTileVersion = 0;
                    }
                }
                file.closeChunksTo(depth);
                file.closeChunk();
            }
        } catch (const ChunkError& chunkError) {
            error = chunkError.what();
            return false;
        }
        if (map.terrain.heights.empty()) {
            error = "the map has no height map";
            return false;
        }
        map.data = std::move(data);
        if (map.terrain.blendTileVersion == 0) {
            map.warnings.push_back("no terrain tiles (BlendTileData)");
        }
        return true;
    }

    void parseSidesList(std::string_view chunkFile, MapFile& map) {
        DataChunkReader file(chunkFile);
        DataChunkReader::Chunk chunk;
        if (!file.openChunk(chunk) || chunk.name != "SidesList") {
            throw ChunkError("not a SidesList chunk");
        }
        MapFile read;
        parseSides(file, chunk, read);
        map.sides = std::move(read.sides);
        map.teams = std::move(read.teams);
        map.scripts = std::move(read.scripts);
    }

    bool isPlausibleObjectHeight(float z) {
        // The engine drops objects far above or below the terrain.
        return z >= -100 * mapXYFactor && z <= 255 * 10 * mapHeightScale;
    }

    float groundHeight(const MapFile& map, float x, float y) {
        return groundHeight(map.terrain, x, y);
    }

    float groundHeight(const MapTerrain& terrain, float x, float y) {
        if (terrain.heights.empty()) {
            return 0;
        }
        const float fx = std::clamp(x / mapXYFactor + float(terrain.border), 0.0f, float(terrain.width - 1));
        const float fy = std::clamp(y / mapXYFactor + float(terrain.border), 0.0f, float(terrain.height - 1));
        const auto x0 = std::min(std::int32_t(fx), terrain.width - 2 < 0 ? 0 : terrain.width - 2);
        const auto y0 = std::min(std::int32_t(fy), terrain.height - 2 < 0 ? 0 : terrain.height - 2);
        const auto x1 = std::min(x0 + 1, terrain.width - 1);
        const auto y1 = std::min(y0 + 1, terrain.height - 1);
        const auto at = [&](std::int32_t i, std::int32_t j) {
            return float(terrain.heights[std::size_t(j * terrain.width + i)]) * mapHeightScale;
        };
        const float tx = fx - float(x0), ty = fy - float(y0);
        const float south = at(x0, y0) * (1 - tx) + at(x1, y0) * tx;
        const float north = at(x0, y1) * (1 - tx) + at(x1, y1) * tx;
        return south * (1 - ty) + north * ty;
    }
}
