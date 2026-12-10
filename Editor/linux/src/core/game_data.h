#pragma once

#include "storage.h"

#include <string>
#include <vector>

namespace end_editor::client {

    // What a game folder brings once the core read it: the maps, the road types, the factions and colors of
    // Play, what a new map starts with, the Terrain.ini textures and the "?" help of the editor's terms.
    struct GameData {
        std::vector<std::string> warnings;
        std::vector<MapListRow> maps;
        std::vector<RoadTypeRow> roadTypes;
        std::vector<FactionRow> factions;
        std::vector<PlayerColorRow> playerColors;
        NewMapRow newMapRow;
        std::vector<TerrainTextureRow> terrainTextures;
        std::vector<EditorTermRow> editorTerms;
    };
}
