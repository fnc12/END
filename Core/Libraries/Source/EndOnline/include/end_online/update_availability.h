#pragma once

#include "end_online/latest_release.h"

#include <optional>
#include <string_view>

namespace end_online {

    // Whether the published release is newer than the running game: only by the version order of Semantic
    // Versioning (release_version_comparator.h). A running version that is not one (an unknown build) is never
    // told to update.
    class UpdateAvailability {
      public:
        std::optional<LatestRelease> newerRelease(std::string_view runningVersion,
                                                  const LatestRelease& latestRelease) const;
    };

}
