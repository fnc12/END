#pragma once

#include "terrain/terrain_type.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // Data/INI/Terrain.ini: texture class name (lower case) -> TGA file under Art/Terrain/.
    std::map<std::string, std::string> parseTerrainTypes(std::string_view text);

    // Data/INI/Terrain.ini: every Terrain block with its fields, in file order; a later block of a name
    // already listed changes that one (the engine's INI keeps one type per name). `defaults` is what a
    // block starts from (DefaultTerrain's fields, Data/INI/Default/Terrain.ini).
    std::vector<TerrainType> parseTerrainTypeList(std::string_view text, const TerrainType& defaults);

    // Data/INI/Roads.ini: the road and bridge types a road or bridge segment is made of (the
    // template name of its two map objects), in file order.
    struct RoadType {
        std::string name;
        bool bridge = false;
    };
    std::vector<RoadType> parseRoadTypes(std::string_view text);

    // Data/INI/PlayerTemplate.ini: the factions a player can play (PlayableSide = Yes), in file
    // order: what the game's -testMapFaction takes.
    struct Faction {
        std::string name;  // e.g. "FactionAmerica"
        std::string side;  // e.g. "America"
    };
    std::vector<Faction> parsePlayableFactions(std::string_view text);

    // Data/Scripts/Scripts.ini: the names WorldBuilder lists script conditions and actions under
    // (its ScriptCondition and ScriptAction blocks replace the code's m_uiName by InternalName,
    // ScriptEngine::addConditionTemplateInfo; WorldBuilder reads the file, the game does not).
    struct ScriptName {
        bool action = false;  // a ScriptAction block, else a ScriptCondition
        std::string internalName;
        std::string uiName;
    };
    std::vector<ScriptName> parseScriptNames(std::string_view text);

    // Data/INI/Multiplayer.ini: the player colors (MultiplayerColor), in file order. The game
    // numbers them in the order it reads them, duplicates too (MultiplayerSettings.cpp).
    struct PlayerColor {
        std::string name;  // e.g. "ColorBlue"
        std::uint32_t rgb = 0xFFFFFF;  // RGBColor, 0xRRGGBB
    };
    std::vector<PlayerColor> parsePlayerColors(std::string_view text);

    // What Data/INI/Water.ini says about standing water for one time of day.
    struct WaterLook {
        std::string texture;  // WaterSet's WaterTexture
        std::array<float, 4> diffuse{1, 1, 1, 1};  // DiffuseColor, 0..1
        std::array<float, 4> transparentDiffuse{1, 1, 1, 0.5f};  // TransparentDiffuseColor (alpha = opacity)
        float repeatCount = 32;  // WaterRepeatCount
        std::string standingTexture;  // WaterTransparency's StandingWaterTexture
        std::array<float, 3> standingColor{1, 1, 1};  // StandingWaterColor
    };

    // `timeOfDay`: 1 morning, 2 afternoon, 3 evening, 4 night (GlobalLighting's numbering).
    WaterLook parseWaterLook(std::string_view text, int timeOfDay);
}
