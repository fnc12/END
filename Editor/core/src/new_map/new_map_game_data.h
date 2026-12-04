#pragma once

#include "new_map/game_data_defaults.h"
#include "terrain/map_texture_class.h"
#include "terrain_ini.h"

#include <string>
#include <vector>

namespace end_editor {

    // What a new map takes from the game besides its settings (NewMap): GameData.ini's defaults, the
    // playable factions of PlayerTemplate.ini (a Skirmish<Faction> side each), the texture class it is
    // painted with (its Terrain.ini name and its tiles, counted from the TGA as WorldBuilder counts them)
    // and the label of its name in map.str.
    struct NewMapGameData {
        GameDataDefaults gameDataDefaults;
        std::vector<Faction> factions;
        MapTextureClass textureClass;
        std::string mapNameLabel;  // WorldInfo's mapName, "MAP:<name>"
    };
}
