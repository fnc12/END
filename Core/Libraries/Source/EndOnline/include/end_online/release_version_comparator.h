#pragma once

#include "end_online/release_version.h"

namespace end_online {

    // The order of Semantic Versioning: the numbers first; then a version with a pre-release comes before the same
    // version without one (1.0.0-rc.1 < 1.0.0); pre-releases compare identifier by identifier, numbers as numbers
    // and below text, text in ASCII order, and a shorter list first when the rest is equal.
    class ReleaseVersionComparator {
      public:
        // Negative when left comes first, 0 when they rank the same, positive when right comes first.
        int compare(const ReleaseVersion& leftReleaseVersion, const ReleaseVersion& rightReleaseVersion) const;

        bool isNewer(const ReleaseVersion& candidateReleaseVersion, const ReleaseVersion& runningReleaseVersion) const;
    };

}
