#pragma once

// What a valid MapContent is (format version 1), checked by the writer before it writes and by the
// reader after it read:
// - map_info: id 1, format_version Format::version, game a Game, converter_version >= 0;
//   map_chunks: id 1;
// - every list in strictly increasing primary key order (positions as integers, map_files names
//   byte by byte), positions >= 0;
// - map_ini names MapFileNames::mapIni or soloIni, each once; map_files names preview, readme or
//   assetUsage, or (END @feature fnc12 17/12/2026) a W3D animation clip of the map, MapAssetFileName, that
//   W3dAnimationFileChecker accepts;
// - every text column valid UTF-8 without a zero byte; map_strings labels not empty.
// Blobs (map_chunks, map_ini text, map_files) may hold any bytes.

#include "map_content.h"

#include <optional>
#include <string>

namespace end_map {

    class ContentChecker {
      public:
        // The first rule the content breaks, or nothing.
        std::optional<std::string> check(const MapContent& mapContent) const;
    };
}
