#pragma once

#include "end_links/map_link.h"
#include "end_links/map_manifest.h"

#include <optional>
#include <string_view>

namespace end_links {

    // map.json of format 1 into a MapManifest, only when every field is there and sound: owner and
    // map equal to the link's, file a MapNameRules::isFileName, installName an isInstallName, the size
    // 1 byte..maximumSize, sha256 an isSha256, title and version 1..128 characters. Anything else
    // (another format, broken JSON, a name that could leave the Maps folder) gives nothing.
    class MapManifestParser {
      public:
        static constexpr std::uint64_t maximumSize = 256ull * 1024 * 1024;

        std::optional<MapManifest> parse(std::string_view json, const MapLink& mapLink) const;
    };

}
