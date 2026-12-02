#include "editor_map_names.h"

#include <algorithm>

namespace end_editor {

    EditorMapNames::EditorMapNames(const MapFile* mapFile,
                                   std::function<bool(std::string_view)> hasObject,
                                   const MapStrings* mapStrings,
                                   const StringTable* stringTable) :
        mapFile(mapFile), hasObject(std::move(hasObject)), mapStrings(mapStrings), stringTable(stringTable) {}

    bool EditorMapNames::hasArea(std::string_view name) const {
        if (!this->mapFile) {
            return false;
        }
        return std::any_of(this->mapFile->polygons.begin(),
                           this->mapFile->polygons.end(),
                           [name](const MapPolygon& polygon) {
                               return polygon.name == name;
                           });
    }

    bool EditorMapNames::hasObjectType(std::string_view name) const {
        return this->hasObject && this->hasObject(name);
    }

    bool EditorMapNames::hasLabel(std::string_view label) const {
        if (this->mapStrings && this->mapStrings->find(label)) {
            return true;
        }
        return this->stringTable && this->stringTable->find(label);
    }
}
