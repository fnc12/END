#include "new_map/new_map_help.h"

namespace end_editor {

    std::vector<EditorTermRow> NewMapHelp::terms() const {
        return {
            EditorTermRow{
                0,
                "new_map",
                "size",
                "Width and height",
                "The playable area in cells; a cell is 10 world units (MAP_XY_FACTOR). The height map has one sample "
                "more per side than cells and the border on every side: WorldBuilder's New dialog makes width + 2 x "
                "border samples per row (HeightMapData). The game plays inside the first boundary, this area. Shipped "
                "multiplayer maps are 270 to 630 samples per side with their border, most 390 to 490. A new map is at "
                "most 1024 x 1024 with its border (owner's decision 7): with the border of 30 at most 964 x 964 "
                "cells."},
            EditorTermRow{
                0,
                "new_map",
                "border",
                "Border",
                "Cells of ground outside the playable area on each side (HeightMapData's borderSize). The game draws "
                "them darker and keeps units and the camera out; they show the land going on past the edge. "
                "WorldBuilder's default is 30, shipped maps have 10 to 200 (70 most often). It counts inside the "
                "1024 x 1024 of a new map: a border of 200 leaves at most 624 x 624 cells."},
            EditorTermRow{
                0,
                "new_map",
                "base_height",
                "Base height",
                "The height of every sample of the new map, in world units. The height map keeps one byte per sample, "
                "steps of 0.625 world units (MAP_HEIGHT_SCALE), so 0 to 159.375; the value is rounded to a step. "
                "WorldBuilder's default is 16 steps, 10 world units, above its Default Water (GameData's "
                "WaterPositionZ, 7): ground below the water's height is sea."},
            EditorTermRow{
                0,
                "new_map",
                "texture",
                "Texture",
                "A TerrainType of Terrain.ini: its Texture (a TGA under Art/Terrain/) cut into tiles of 64 x 64 "
                "pixels, a cell showing a quarter of a tile (BlendTileData's texture classes, "
                "getTileNdxForClass). Class is WorldBuilder's palette group. RestrictConstruction = Yes means "
                "nothing can be built on it (BuildAssistant). Painting other textures comes with the texture tools."},
            EditorTermRow{
                0,
                "new_map",
                "start_positions",
                "Start positions",
                "The waypoints Player_1_Start, Player_2_Start, ...: where each player's first buildings go "
                "(GameLogic::startNewGame) and, with Player_<n>_Rally, their rally point. The game counts them from "
                "1 up to the first number missing (MapCache), at most 8; a map with two or more is in the Skirmish "
                "and Network lists, its name followed by the count, \"Hormuz (4)\"; with fewer it is a mission "
                "map, not listed there. A new map places them on a ring; drag them, or map.start / map.starts."},
            EditorTermRow{
                0,
                "new_map",
                "default_water",
                "Default Water",
                "Every new map gets the water area WorldBuilder's New makes: a polygon trigger named \"Default "
                "Water\" with the water flag, over the whole map with its border, at GameData.ini's WaterPositionZ "
                "(7 world units). Ground below its height is sea (TerrainLogic::isUnderwater): on a map of base "
                "height above it there is no water until the ground is lowered. The Water tool changes its height "
                "and outline like any water area's."},
            EditorTermRow{
                0,
                "new_map",
                "sides",
                "Skirmish sides",
                "A new map's SidesList, what every shipped multiplayer map has: the neutral player, PlyrCivilian "
                "(FactionCivilian) and one Skirmish<Faction> per playable faction of PlayerTemplate.ini "
                "(WorldBuilder's "
                "\"Add skirmish players\"). The game moves them aside for a skirmish game and an AI player looks for "
                "the side of its faction there (Player::init); without it the AI does not work. Their scripts are "
                "empty, so the game uses its own SkirmishScripts.scb."},
            EditorTermRow{0,
                          "new_map",
                          "lighting",
                          "Lighting and time of day",
                          "A new map's GlobalLighting and WorldInfo come from the game's own defaults in GameData.ini "
                          "(TimeOfDay, "
                          "Weather, TerrainLighting... and TerrainObjectsLighting...), never from the map open before "
                          "(WorldBuilder kept the previous map's)."},
        };
    }
}
