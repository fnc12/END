#pragma once

#include "map_document.h"
#include "map_strings.h"
#include "string_table.h"
#include "terrain_ini.h"

#include "end_triggers/map_names.h"

#include <functional>
#include <span>
#include <string_view>

namespace end_editor {

    // The open map's names for the checker (END-TRIGGERS-DESIGN.md 5.4): its areas (polygon
    // triggers), the object types of the game and of its map.ini, the string labels of its
    // map.str and of the game's string table, the names of its placed objects (objectName) and of its waypoints
    // (waypointName), the sides of the game's playable factions (PlayerTemplate.ini).
    class EditorMapNames : public etg::MapNames {
      public:
        EditorMapNames(const MapDocument* mapDocument,
                       std::function<bool(std::string_view)> hasObject,
                       const MapStrings* mapStrings,
                       const StringTable* stringTable,
                       std::span<const Faction> playableFactions);

        bool hasArea(std::string_view name) const override;

        bool hasObjectType(std::string_view name) const override;

        bool hasLabel(std::string_view label) const override;

        bool hasObjectName(std::string_view name) const override;

        bool hasWaypointName(std::string_view name) const override;

        bool hasSide(std::string_view name) const override;

      private:
        const MapDocument* mapDocument;
        std::function<bool(std::string_view)> hasObject;
        const MapStrings* mapStrings;
        const StringTable* stringTable;
        std::span<const Faction> playableFactions;
    };
}
