#pragma once

#include "end_links/map_manifest.h"

#include <string>
#include <string_view>

namespace end_links {

    // Whether downloaded (or installed) bytes are the map the manifest describes: the same size and
    // the same SHA-256.
    class MapFileChecker {
      public:
        bool matches(std::string_view bytes, const MapManifest& mapManifest) const;

        // Lowercase hex.
        std::string sha256(std::string_view bytes) const;
    };

}
