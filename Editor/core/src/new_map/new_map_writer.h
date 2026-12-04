#pragma once

#include "new_map/commands/new_map.h"
#include "new_map/new_map_game_data.h"
#include "terrain/map_terrain.h"

#include <string>

namespace end_editor {

    // Writes a new map's .map bytes (END-TERRAIN-EDITOR-DESIGN.md 1.9) in the chunks and versions
    // WorldBuilder writes (WorldHeightMapEdit::saveToFile, CWorldBuilderDoc::Serialize), in its order:
    // HeightMapData 4 and BlendTileData 8 (every sample at the base height, every cell its tile of the one
    // texture class, getTileNdxForClass; the passability bits by the engine's rule), WorldInfo 1 (mapName,
    // weather), SidesList 3 (the neutral player, PlyrCivilian and one Skirmish<Faction> per playable faction,
    // each with its default team, no scripts), ObjectsList 3 (empty: NewMapBuilder places the start
    // waypoints), PolygonTriggers 4 (WorldBuilder's "Default Water" over the whole map at GameData's
    // WaterPositionZ), GlobalLighting 3 (GameData's lights) and WaypointsList 1 (no links).
    class NewMapWriter {
      public:
        // The name of the water area every new map gets (CWorldBuilderDoc::OnNewDocument).
        static constexpr const char* defaultWaterName = "Default Water";

        // W3DShadowManager's shadow color when nothing changed it (W3DShadow.cpp), what WorldBuilder
        // writes at the end of GlobalLighting for a new map.
        static constexpr std::uint32_t defaultShadowColor = 0x7FA0A0A0;

        std::string write(const NewMap& newMap, const NewMapGameData& newMapGameData) const;

        // The terrain alone (HeightMapData and BlendTileData as the engine holds them).
        MapTerrain terrain(const NewMap& newMap, const MapTextureClass& mapTextureClass) const;
    };
}
