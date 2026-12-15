#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace end_online {

    // A version as Semantic Versioning 2.0.0 writes it: MAJOR.MINOR.PATCH, then an optional pre-release
    // ("-rc.1": its dot separated identifiers). A build part ("+...") has no say in the order and is not kept.
    // END's own versions (end-version.txt) are MAJOR.MINOR.PATCH.
    struct ReleaseVersion {
        std::uint64_t majorNumber = 0;
        std::uint64_t minorNumber = 0;
        std::uint64_t patchNumber = 0;
        std::vector<std::string> preRelease;

        bool operator==(const ReleaseVersion&) const = default;
    };

}
