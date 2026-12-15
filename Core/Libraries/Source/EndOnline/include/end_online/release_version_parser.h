#pragma once

#include "end_online/release_version.h"

#include <optional>
#include <string_view>

namespace end_online {

    // Reads a version as Semantic Versioning writes it (release_version.h); a leading "v" is allowed. Nothing for
    // anything else: no number left out, no leading zero in a number, no empty identifier, no other character.
    class ReleaseVersionParser {
      public:
        std::optional<ReleaseVersion> parse(std::string_view text) const;
    };

}
