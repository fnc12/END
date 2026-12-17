#include "end_map/map_animation_files.h"

#include "end_map/format_version_rule.h"

#include <algorithm>

namespace end_map {

    void MapAnimationFiles::addTo(MapContent& mapContent,
                                  const std::map<std::string, std::string>& animationFiles) const {
        for (const auto& [name, bytes]: animationFiles) {
            std::erase_if(mapContent.mapFiles, [&name](const MapFileRow& mapFileRow) {
                return mapFileRow.name == name;
            });
            mapContent.mapFiles.push_back(MapFileRow{name, std::vector<char>(bytes.begin(), bytes.end())});
        }
        std::sort(mapContent.mapFiles.begin(),
                  mapContent.mapFiles.end(),
                  [](const MapFileRow& left, const MapFileRow& right) {
                      return left.name < right.name;
                  });
        const FormatVersionRule formatVersionRule;
        mapContent.mapInfo.formatVersion = formatVersionRule.requiredVersion(mapContent);
    }
}
