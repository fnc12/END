#include "end_online/release_version_comparator.h"

#include <string_view>

namespace end_online {

    namespace {

        bool isNumeric(std::string_view identifier) {
            for (const char character: identifier) {
                if (character < '0' || character > '9') {
                    return false;
                }
            }
            return !identifier.empty();
        }

        int compareNumbers(std::uint64_t left, std::uint64_t right) {
            if (left < right) {
                return -1;
            }
            if (left > right) {
                return 1;
            }
            return 0;
        }

        // Numeric identifiers have no leading zero (ReleaseVersionParser), so the longer one is the bigger number.
        int compareIdentifiers(std::string_view left, std::string_view right) {
            const bool leftNumeric = isNumeric(left);
            const bool rightNumeric = isNumeric(right);
            if (leftNumeric && rightNumeric) {
                if (left.size() != right.size()) {
                    return left.size() < right.size() ? -1 : 1;
                }
            }
            if (leftNumeric != rightNumeric) {
                return leftNumeric ? -1 : 1;
            }
            const int textOrder = left.compare(right);
            if (textOrder < 0) {
                return -1;
            }
            return textOrder > 0 ? 1 : 0;
        }

    }

    int ReleaseVersionComparator::compare(const ReleaseVersion& leftReleaseVersion,
                                          const ReleaseVersion& rightReleaseVersion) const {
        if (const int order = compareNumbers(leftReleaseVersion.majorNumber, rightReleaseVersion.majorNumber)) {
            return order;
        }
        if (const int order = compareNumbers(leftReleaseVersion.minorNumber, rightReleaseVersion.minorNumber)) {
            return order;
        }
        if (const int order = compareNumbers(leftReleaseVersion.patchNumber, rightReleaseVersion.patchNumber)) {
            return order;
        }
        const std::vector<std::string>& left = leftReleaseVersion.preRelease;
        const std::vector<std::string>& right = rightReleaseVersion.preRelease;
        if (left.empty() || right.empty()) {
            if (left.empty() && right.empty()) {
                return 0;
            }
            return left.empty() ? 1 : -1;
        }
        for (size_t index = 0; index < left.size() && index < right.size(); ++index) {
            if (const int order = compareIdentifiers(left.at(index), right.at(index))) {
                return order;
            }
        }
        return compareNumbers(left.size(), right.size());
    }

    bool ReleaseVersionComparator::isNewer(const ReleaseVersion& candidateReleaseVersion,
                                           const ReleaseVersion& runningReleaseVersion) const {
        return this->compare(candidateReleaseVersion, runningReleaseVersion) > 0;
    }

}
