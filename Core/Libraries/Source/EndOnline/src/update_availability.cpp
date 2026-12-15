#include "end_online/update_availability.h"

#include "end_online/release_version_comparator.h"
#include "end_online/release_version_parser.h"

namespace end_online {

    std::optional<LatestRelease> UpdateAvailability::newerRelease(std::string_view runningVersion,
                                                                  const LatestRelease& latestRelease) const {
        const std::optional<ReleaseVersion> running = ReleaseVersionParser().parse(runningVersion);
        if (!running || !ReleaseVersionComparator().isNewer(latestRelease.version, *running)) {
            return std::nullopt;
        }
        return latestRelease;
    }

}
