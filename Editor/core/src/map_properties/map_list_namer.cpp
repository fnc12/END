#include "map_properties/map_list_namer.h"

namespace end_editor {

    MapListName MapListNamer::name(std::string_view label,
                                   const MapStrings& mapStrings,
                                   const StringTable& gameStrings,
                                   std::string_view fileName,
                                   int startPositions) const {
        MapListName mapListName;
        if (label.empty()) {
            mapListName.text = std::string(fileName);
            mapListName.source = "file";
        } else if (const auto* gameText = gameStrings.find(label)) {
            mapListName.text = *gameText;
            mapListName.source = "game";
        } else if (const auto* mapText = mapStrings.find(label)) {
            mapListName.text = *mapText;
            mapListName.source = "map.str";
        } else {
            mapListName.text = "MISSING: '" + std::string(label) + "'";
            mapListName.source = "missing";
        }
        if (startPositions >= 2) {
            mapListName.text += " (" + std::to_string(startPositions) + ")";
        }
        return mapListName;
    }
}
