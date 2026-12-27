#include "editor_map_names.h"

#include "data_chunk.h"

#include <algorithm>

namespace end_editor {

    EditorMapNames::EditorMapNames(const MapDocument* mapDocument,
                                   std::function<bool(std::string_view)> hasObject,
                                   const MapStrings* mapStrings,
                                   const StringTable* stringTable,
                                   std::span<const Faction> playableFactions) :
        mapDocument(mapDocument), hasObject(std::move(hasObject)), mapStrings(mapStrings), stringTable(stringTable),
        playableFactions(playableFactions) {}

    bool EditorMapNames::hasArea(std::string_view name) const {
        if (!this->mapDocument) {
            return false;
        }
        const std::vector<MapPolygon>& polygons = this->mapDocument->map().polygons;
        return std::any_of(polygons.begin(), polygons.end(), [name](const MapPolygon& polygon) {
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

    bool EditorMapNames::hasObjectName(std::string_view name) const {
        if (!this->mapDocument) {
            return false;
        }
        const std::vector<MapDocument::Object>& objects = this->mapDocument->objects();
        return std::any_of(objects.begin(), objects.end(), [name](const MapDocument::Object& documentObject) {
            if (documentObject.id == 0 || documentObject.removed) {
                return false;
            }
            const DictValue* objectName = findDictValue(documentObject.object.properties, "objectName");
            return objectName && objectName->text() == name;
        });
    }

    bool EditorMapNames::hasWaypointName(std::string_view name) const {
        if (!this->mapDocument) {
            return false;
        }
        const std::vector<MapDocument::Object>& objects = this->mapDocument->objects();
        return std::any_of(objects.begin(), objects.end(), [name](const MapDocument::Object& documentObject) {
            if (documentObject.id == 0 || documentObject.removed ||
                documentObject.object.templateName != waypointTemplate) {
                return false;
            }
            const DictValue* waypointName = findDictValue(documentObject.object.properties, "waypointName");
            return waypointName && waypointName->text() == name;
        });
    }

    bool EditorMapNames::hasSide(std::string_view name) const {
        return std::any_of(this->playableFactions.begin(),
                           this->playableFactions.end(),
                           [name](const Faction& faction) {
                               return faction.side == name;
                           });
    }
}
