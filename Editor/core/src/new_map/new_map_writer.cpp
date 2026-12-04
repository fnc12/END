#include "new_map/new_map_writer.h"

#include "data_chunk_writer.h"
#include "map_file.h"
#include "terrain/cliff_rule.h"
#include "terrain/terrain_encoder.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace end_editor {

    namespace {
        DictValue ascii(const char* key, std::string text) {
            return DictValue{key, AsciiText{std::move(text)}};
        }

        DictValue unicode(const char* key, std::string text) {
            return DictValue{key, UnicodeText{std::move(text)}};
        }

        DictValue boolean(const char* key, bool value) {
            return DictValue{key, value};
        }

        DictValue integer(const char* key, std::int32_t value) {
            return DictValue{key, value};
        }

        // A side as WorldBuilder's "Add skirmish players" makes it (PlayerListDlg's addSide): its
        // dictionary in that order.
        Dict side(std::string playerName, bool human, std::string displayName, std::string faction) {
            return {ascii("playerName", std::move(playerName)),
                    boolean("playerIsHuman", human),
                    unicode("playerDisplayName", std::move(displayName)),
                    ascii("playerFaction", std::move(faction)),
                    ascii("playerEnemies", ""),
                    ascii("playerAllies", "")};
        }

        void writeLight(DataChunkWriter& writer, const MapLight& mapLight) {
            for (const auto* values: {&mapLight.ambient, &mapLight.diffuse, &mapLight.direction}) {
                for (const auto value: *values) {
                    writer.writeReal(value);
                }
            }
        }
    }

    MapTerrain NewMapWriter::terrain(const NewMap& newMap, const MapTextureClass& mapTextureClass) const {
        MapTerrain mapTerrain;
        mapTerrain.heightMapVersion = TerrainEncoder::heightMapVersion;
        mapTerrain.blendTileVersion = TerrainEncoder::blendTileVersion;
        mapTerrain.width = newMap.width + 2 * newMap.border;
        mapTerrain.height = newMap.height + 2 * newMap.border;
        mapTerrain.border = newMap.border;
        // WorldHeightMapEdit's constructor: one boundary, the playable area.
        mapTerrain.boundaries.push_back(TerrainBoundary{newMap.width, newMap.height});
        const auto samples = std::size_t(mapTerrain.width) * std::size_t(mapTerrain.height);
        const auto step = std::uint8_t(std::clamp(std::floor(newMap.baseHeight / mapHeightScale + 0.5f), 0.0f, 255.0f));
        mapTerrain.heights.assign(samples, step);
        // getTileNdxForClass with the class's tiles first in the map's tile list.
        mapTerrain.tileIndexes.resize(samples);
        const auto classWidth = std::max(mapTextureClass.width, 1);
        for (std::int32_t y = 0; y < mapTerrain.height; ++y) {
            for (std::int32_t x = 0; x < mapTerrain.width; ++x) {
                const auto tile =
                    mapTextureClass.firstTile + (x / 2) % classWidth + classWidth * ((y / 2) % classWidth);
                mapTerrain.tileIndexes.at(std::size_t(y) * std::size_t(mapTerrain.width) + std::size_t(x)) =
                    std::int16_t((tile << 2) + 2 * (y & 1) + (x & 1));
            }
        }
        mapTerrain.blendTileIndexes.assign(samples, 0);
        mapTerrain.extraBlendTileIndexes.assign(samples, 0);
        mapTerrain.cliffInfoIndexes.assign(samples, 0);
        const CliffRule cliffRule;
        mapTerrain.cellCliffState.assign(std::size_t(cliffRule.rowBytes(mapTerrain)) * std::size_t(mapTerrain.height),
                                         0);
        cliffRule.initCliffFlagsFromHeights(mapTerrain);
        mapTerrain.bitmapTileCount = mapTextureClass.numTiles;
        mapTerrain.textureClasses.push_back(mapTextureClass);
        // Slot 0 of each table is "none" (m_numBlendedTiles and m_numCliffInfo start at 1).
        mapTerrain.blendTiles.resize(1);
        mapTerrain.cliffInfos.resize(1);
        return mapTerrain;
    }

    std::string NewMapWriter::write(const NewMap& newMap, const NewMapGameData& newMapGameData) const {
        DataChunkWriter writer;
        const TerrainEncoder terrainEncoder;
        const auto mapTerrain = this->terrain(newMap, newMapGameData.textureClass);

        writer.openChunk("HeightMapData", TerrainEncoder::heightMapVersion);
        writer.writeBytes(terrainEncoder.encodeHeightMapData(mapTerrain));
        writer.closeChunk();
        writer.openChunk("BlendTileData", TerrainEncoder::blendTileVersion);
        writer.writeBytes(terrainEncoder.encodeBlendTileData(mapTerrain));
        writer.closeChunk();

        // K_WORLDDICT_VERSION_1; written before SidesList, as the engine needs.
        const auto& gameDataDefaults = newMapGameData.gameDataDefaults;
        writer.openChunk("WorldInfo", 1);
        writer.writeDict({ascii("mapName", newMapGameData.mapNameLabel), integer("weather", gameDataDefaults.weather)});
        writer.closeChunk();

        // K_SIDES_DATA_VERSION_3: the sides, each with an empty build list, then the teams, then
        // PlayerScriptsList with an empty ScriptList per side (the engine loads SkirmishScripts.scb).
        std::vector<Dict> sides;
        // SidesList::addPlayerByTemplate(""): the neutral player, its allies before its enemies.
        sides.push_back({ascii("playerName", ""),
                         boolean("playerIsHuman", false),
                         unicode("playerDisplayName", "Neutral"),
                         ascii("playerFaction", ""),
                         ascii("playerAllies", ""),
                         ascii("playerEnemies", "")});
        sides.push_back(side("PlyrCivilian", false, "PlyrCivilian", "FactionCivilian"));
        for (const auto& faction: newMapGameData.factions) {
            constexpr std::string_view prefix = "Faction";
            const std::string_view factionName = faction.name;
            const auto playerName =
                "Skirmish" +
                std::string(factionName.starts_with(prefix) ? factionName.substr(prefix.size()) : factionName);
            sides.push_back(side(playerName, false, playerName, faction.name));
        }
        writer.openChunk("SidesList", 3);
        writer.writeInt(std::int32_t(sides.size()));
        for (const auto& dict: sides) {
            writer.writeDict(dict);
            writer.writeInt(0);
        }
        // SidesList::validateSides: a default team "team<player>" per player, a singleton it owns.
        writer.writeInt(std::int32_t(sides.size()));
        for (const auto& dict: sides) {
            const std::string playerName(findDictValue(dict, "playerName")->text());
            writer.writeDict({ascii("teamName", "team" + playerName),
                              ascii("teamOwner", playerName),
                              boolean("teamIsSingleton", true)});
        }
        writer.openChunk("PlayerScriptsList", 1);
        for (std::size_t index = 0; index < sides.size(); ++index) {
            writer.openChunk("ScriptList", 1);
            writer.closeChunk();
        }
        writer.closeChunk();
        writer.closeChunk();

        writer.openChunk("ObjectsList", 3);
        writer.closeChunk();

        // K_TRIGGERS_VERSION_4: WorldBuilder's "Default Water" over the whole map, border included, at
        // WaterPositionZ (an ICoord3D: whole units, truncated).
        writer.openChunk("PolygonTriggers", 4);
        writer.writeInt(1);
        writer.writeAsciiString(defaultWaterName);
        writer.writeAsciiString("");
        writer.writeInt(1);  // m_triggerID
        writer.writeByte(1);  // m_isWaterArea
        writer.writeByte(0);  // m_isRiver
        writer.writeInt(0);  // m_riverStart
        writer.writeInt(4);
        const auto low = -newMap.border * std::int32_t(mapXYFactor);
        const auto east = (newMap.width + newMap.border) * std::int32_t(mapXYFactor);
        const auto north = (newMap.height + newMap.border) * std::int32_t(mapXYFactor);
        const auto waterHeight = std::int32_t(gameDataDefaults.waterPositionZ);
        for (const auto& [x, y]: {std::array<std::int32_t, 2>{low, low},
                                  std::array<std::int32_t, 2>{east, low},
                                  std::array<std::int32_t, 2>{east, north},
                                  std::array<std::int32_t, 2>{low, north}}) {
            writer.writeInt(x);
            writer.writeInt(y);
            writer.writeInt(waterHeight);
        }
        writer.closeChunk();

        // K_LIGHTING_VERSION_3: the time of day, then per time of day terrain light 0, object lights 0..2,
        // terrain lights 1 and 2; then the shadow color.
        writer.openChunk("GlobalLighting", 3);
        writer.writeInt(gameDataDefaults.timeOfDay);
        for (std::size_t time = 0; time < 4; ++time) {
            const auto& terrainLights = gameDataDefaults.terrainLights.at(time);
            const auto& objectLights = gameDataDefaults.objectLights.at(time);
            writeLight(writer, terrainLights.at(0));
            writeLight(writer, objectLights.at(0));
            writeLight(writer, objectLights.at(1));
            writeLight(writer, objectLights.at(2));
            writeLight(writer, terrainLights.at(1));
            writeLight(writer, terrainLights.at(2));
        }
        writer.writeInt(std::int32_t(defaultShadowColor));
        writer.closeChunk();

        writer.openChunk("WaypointsList", 1);  // K_WAYPOINTS_VERSION_1
        writer.writeInt(0);
        writer.closeChunk();
        return writer.file();
    }
}
