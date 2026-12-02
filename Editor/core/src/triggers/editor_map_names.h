#pragma once

#include "map_file.h"
#include "map_strings.h"
#include "string_table.h"

#include "end_triggers/map_names.h"

#include <functional>
#include <string_view>

namespace end_editor {

    // The open map's names for the checker (END-TRIGGERS-DESIGN.md 5.4): its areas (polygon
    // triggers), the object types of the game and of its map.ini, and the string labels of its
    // map.str and of the game's string table.
    class EditorMapNames : public etg::MapNames {
      public:
        EditorMapNames(const MapFile* mapFile,
                       std::function<bool(std::string_view)> hasObject,
                       const MapStrings* mapStrings,
                       const StringTable* stringTable);

        bool hasArea(std::string_view name) const override;

        bool hasObjectType(std::string_view name) const override;

        bool hasLabel(std::string_view label) const override;

      private:
        const MapFile* mapFile;
        std::function<bool(std::string_view)> hasObject;
        const MapStrings* mapStrings;
        const StringTable* stringTable;
    };
}
