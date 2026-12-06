#pragma once

#include "data_chunk.h"
#include "map_scripts.h"
#include "terrain/map_terrain.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // World units per height map cell and per height step (MapObject.h).
    constexpr float mapXYFactor = 10.0f;
    constexpr float mapHeightScale = mapXYFactor / 16.0f;

    struct MapObject {
        float x = 0, y = 0, z = 0;  // z: height above the ground
        float angle = 0;  // radians about Z
        std::int32_t flags = 0;
        std::string templateName;
        Dict properties;
        std::size_t chunk = 0;  // its chunk in MapFile::objectChunks
    };

    // Where a chunk is in MapFile::data: its 10-byte header starts at `header`, its data ends at
    // `end`.
    struct MapChunkSpan {
        std::string name;
        std::uint16_t version = 0;
        std::size_t header = 0, end = 0;
    };
    // MapObject.h flags.
    constexpr std::int32_t mapObjectRoadFlags = 0x02 | 0x04;
    constexpr std::int32_t mapObjectBridgeFlags = 0x10 | 0x20;
    constexpr std::int32_t mapObjectDontRender = 0x100;
    constexpr std::int32_t mapObjectRoadPoint1 = 0x02, mapObjectRoadPoint2 = 0x04;
    constexpr std::int32_t mapObjectRoadCornerAngled = 0x08, mapObjectRoadCornerTight = 0x40;
    constexpr std::int32_t mapObjectBridgePoint1 = 0x10, mapObjectBridgePoint2 = 0x20;

    // A polygon trigger of the PolygonTriggers chunk (the engine's PolygonTrigger,
    // Core/GameEngine/Include/GameLogic/PolygonTrigger.h): what scripts call a trigger area, and with
    // `water` a water area (a river with `river` too).
    struct MapPolygon {
        std::string name;  // m_triggerName: scripts find it by this name (the first of that name)
        std::string layer;  // m_layerName (chunk version 4): WorldBuilder's layer, the game ignores it
        std::int32_t id = 0;  // m_triggerID
        bool water = false;  // m_isWaterArea (version 2)
        bool river = false;  // m_isRiver (version 3)
        std::int32_t riverStart = 0;  // m_riverStart (version 3)
        std::vector<std::array<std::int32_t, 3>> points;  // world units, whole numbers
        bool operator==(const MapPolygon&) const = default;
    };

    struct MapLight {
        std::array<float, 3> ambient{}, diffuse{}, direction{0, 0, -1};
        bool operator==(const MapLight&) const = default;
    };

    // Lighting of one time of day (1 morning .. 4 night): terrain and object light 0.
    struct MapLighting {
        std::int32_t timeOfDay = 2;
        std::array<MapLight, 4> terrain{}, objects{};
        std::uint32_t shadowColor = 0;
    };

    struct MapSide {
        Dict player;
        int buildListCount = 0;
    };

    // Everything the editor reads from a .map file.
    struct MapFile {
        MapTerrain terrain;  // HeightMapData and BlendTileData (terrain/map_terrain.h)

        Dict worldInfo;
        std::vector<MapSide> sides;
        std::vector<Dict> teams;
        MapScripts scripts;  // SidesList's PlayerScriptsList (map_scripts.h)
        std::vector<MapObject> objects;
        std::vector<MapPolygon> polygons;
        std::uint16_t polygonsVersion = 0;  // of the PolygonTriggers chunk, 0 when the map has none
        // WaypointsList: links between waypoints, by their waypointID (from, to).
        std::vector<std::array<std::int32_t, 2>> waypointLinks;
        bool hasLighting = false;
        MapLighting lighting;

        std::vector<std::string> chunkNames;  // top-level chunks, in file order
        std::vector<std::string> warnings;

        // What writing the file back needs (map_document.h): the unpacked bytes, where the table
        // of contents ends, its names, the top-level chunks and the children of ObjectsList (every
        // one, also those the engine drops). Chunks are copied from `data` as they are.
        std::string data;
        std::size_t tableEnd = 0;
        std::map<std::uint32_t, std::string> names;
        std::vector<MapChunkSpan> chunks;
        std::vector<MapChunkSpan> objectChunks;
        std::uint16_t objectsVersion = 0;  // of the ObjectsList chunk, 0 when the map has none
    };

    // Whether the engine keeps an object at this height above the ground (it drops the others
    // while reading the map).
    bool isPlausibleObjectHeight(float z);

    // Parses a .map file (compressed or not). Returns false and sets `error` when the file cannot
    // be read at all; damaged or unexpected parts that can be skipped become warnings.
    bool parseMap(std::string_view bytes, MapFile& map, std::string& error);

    // Reads the SidesList again from a chunk file of that one chunk (SingleChunkFile): the sides, teams and
    // scripts of `map` are replaced. Throws ChunkError when the sides or teams cannot be read (script lists
    // that cannot be read become MapScripts::problems, as when a map is opened).
    void parseSidesList(std::string_view chunkFile, MapFile& map);

    // Height of the ground at a world position (bilinear over the height map, in world units).
    float groundHeight(const MapTerrain& terrain, float x, float y);

    float groundHeight(const MapFile& map, float x, float y);
}
