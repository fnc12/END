#pragma once

// The key of a converted EA map in the converter cache (END-TRIGGERS-DESIGN.md 7.6): the SHA-256 of
// the converter version, the format version, the game, and for each source in a fixed order (the
// .map, map.ini, solo.ini, map.str, the preview, readme.txt, assetusage.txt) whether it exists and
// the SHA-256 of its bytes. The converter's output is a function of exactly these, so the same key
// means the same content; any change of a source file, a side file that appears or goes, another
// game or another converter version is another key.

#include "ea_map_sources.h"

#include <string>

namespace end_map {

    class EaMapCacheKey {
      public:
        // 64 lowercase hex digits (a file name on every platform).
        std::string compute(const EaMapSources& eaMapSources) const;
    };
}
