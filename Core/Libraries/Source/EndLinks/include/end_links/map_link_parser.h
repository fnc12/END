#pragma once

#include "end_links/map_link.h"

#include <optional>
#include <string_view>

namespace end_links {

    // Reads endrts://map/<owner>/<map>[/][?mode=skirmish|online]. The scheme and "map" in any case;
    // owner and map as MapNameRules::isName (no percent escapes, no dots: no way out of a folder).
    // Other query parameters are ignored; a mode other than skirmish or online, a fragment, a user,
    // a port, more path parts or more than 512 characters give nothing.
    class MapLinkParser {
      public:
        std::optional<MapLink> parse(std::string_view link) const;

        // Whether the text starts with endrts: (any case): a link for the game, valid or not.
        bool isGameLink(std::string_view text) const;
    };

}
