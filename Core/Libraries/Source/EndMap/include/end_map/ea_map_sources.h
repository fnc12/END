#pragma once

// An EA map as the engine finds it in its folder (Maps/<name>/): the .map and the side files that
// exist, as bytes. Views: the caller keeps the bytes while EaMapConverter runs.

#include "game.h"

#include <optional>
#include <string_view>

namespace end_map {

    struct EaMapSources {
        Game game = Game::zeroHour;

        std::string_view map;  // <name>.map, as it is (a RefPack-compressed one too)

        std::optional<std::string_view> mapIni;  // map.ini

        std::optional<std::string_view> soloIni;  // solo.ini

        std::optional<std::string_view> mapStringFile;  // map.str

        std::optional<std::string_view> preview;  // <name>.tga

        std::optional<std::string_view> readme;  // readme.txt

        std::optional<std::string_view> assetUsage;  // assetusage.txt
    };
}
