#pragma once

// An EA map into END map content (END-TRIGGERS-DESIGN.md 7.6): map_chunks = the .map bytes;
// map_ini = map.ini, then solo.ini (the engine's load order), positions 0.. over the files that
// exist; map_strings = map.str read by MapStringFile; map_files = the preview, readme.txt and
// assetusage.txt that exist; map_info = format version, game, converter version. No triggers, no
// predefined initial values. Deterministic by construction: the result is a function of the source
// bytes, the game and `version` only (no time, path, locale or unordered container), so its digest
// is the same on every platform. The editor's "Save as END map" uses it too.

#include "ea_map_sources.h"
#include "map_content.h"

#include <cstdint>

namespace end_map {

    class EaMapConverter {
      public:
        // Goes up whenever the output for the same sources changes: a different version gives a
        // different identity, and the game then transfers the host's converted map (7.6).
        // 1: phase 2a. 2: a map.str with the UTF-8 byte order mark is read as UTF-8 (7.13).
        static constexpr std::int64_t version = 2;

        MapContent convert(const EaMapSources& eaMapSources) const;
    };
}
