#pragma once

#include "end_online/latest_release.h"

#include <optional>
#include <string_view>

namespace end_online {

    // Reads latest.json: {"version": "0.1.5", "commit": "...", "url": "https://endrts.com/download/", "date": "..."}.
    // "version" (Semantic Versioning) and "url" (https only: the game opens it in the browser) must be there;
    // "commit" (hex digits) and "date" may be left out. Unknown fields are ignored, so the site may add some.
    // Nothing for anything else.
    class LatestReleaseParser {
      public:
        std::optional<LatestRelease> parse(std::string_view body) const;
    };

}
