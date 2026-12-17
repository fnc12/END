#pragma once

// END @feature fnc12 17/12/2026 Puts a map's own animation clips into its content: map_files in name order (its
// primary key's) and map_info.format_version the one the content then needs (FormatVersionRule).

#include "map_content.h"

#include <map>
#include <string>

namespace end_map {

    class MapAnimationFiles {
      public:
        // Each file name to its bytes ("art/w3d/<clip>.w3d", MapAssetFileName); a name already in map_files is
        // replaced.
        void addTo(MapContent& mapContent, const std::map<std::string, std::string>& animationFiles) const;
    };
}
