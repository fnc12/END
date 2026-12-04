#include "new_map/new_map_builder.h"

#include "map_document.h"
#include "map_file.h"

namespace end_editor {

    std::string
    NewMapBuilder::build(const NewMap& newMap, const NewMapGameData& newMapGameData, std::string& error) const {
        MapFile mapFile;
        if (!parseMap(this->newMapWriter.write(newMap, newMapGameData), mapFile, error)) {
            return {};
        }
        MapDocument mapDocument(std::move(mapFile));
        const std::array<float, 4> playable{0,
                                            0,
                                            float(newMap.width) * mapXYFactor,
                                            float(newMap.height) * mapXYFactor};
        for (int start = 1; start <= newMap.startPositions; ++start) {
            const auto at = this->startPositionRing.position(start, newMap.startPositions, playable);
            mapDocument.placeNamedWaypoint(at.x, at.y, "Player_" + std::to_string(start) + "_Start");
        }
        error.clear();
        return mapDocument.save();
    }
}
