#pragma once

#include "end_online/release_version.h"

#include <string>

namespace end_online {

    // What endrts.com/download/latest.json says about the newest END release (website/build_site.py writes it).
    struct LatestRelease {
        ReleaseVersion version;
        // The version as the file writes it ("0.1.5"), for the main menu's line.
        std::string versionText;
        // The release's commit (hex digits), empty when the file has none.
        std::string commit;
        // The download page, always https.
        std::string url;
        // The release date (YYYY-MM-DD), empty when the file has none.
        std::string date;
    };

}
