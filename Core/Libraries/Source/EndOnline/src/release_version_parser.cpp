#include "end_online/release_version_parser.h"

#include <limits>

namespace end_online {

    namespace {

        bool isDigit(char character) {
            return character >= '0' && character <= '9';
        }

        bool isIdentifierCharacter(char character) {
            return isDigit(character) || (character >= 'A' && character <= 'Z') ||
                   (character >= 'a' && character <= 'z') || character == '-';
        }

        bool isNumber(std::string_view text) {
            if (text.empty()) {
                return false;
            }
            for (const char character: text) {
                if (!isDigit(character)) {
                    return false;
                }
            }
            return true;
        }

        // A number without a leading zero (0 itself is one) that fits.
        std::optional<std::uint64_t> numberOf(std::string_view text) {
            if (!isNumber(text) || (text.size() > 1 && text.front() == '0')) {
                return std::nullopt;
            }
            std::uint64_t value = 0;
            for (const char character: text) {
                const std::uint64_t digit = static_cast<std::uint64_t>(character - '0');
                if (value > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) {
                    return std::nullopt;
                }
                value = value * 10 + digit;
            }
            return value;
        }

        // The dot separated identifiers of a pre-release or a build part; false when one is empty or has another
        // character. A numeric pre-release identifier must not have a leading zero.
        bool
        readIdentifiers(std::string_view text, bool numericWithoutLeadingZero, std::vector<std::string>& identifiers) {
            size_t start = 0;
            while (true) {
                const size_t dot = text.find('.', start);
                const std::string_view identifier =
                    text.substr(start, dot == std::string_view::npos ? std::string_view::npos : dot - start);
                if (identifier.empty()) {
                    return false;
                }
                for (const char character: identifier) {
                    if (!isIdentifierCharacter(character)) {
                        return false;
                    }
                }
                if (numericWithoutLeadingZero && isNumber(identifier) && identifier.size() > 1 &&
                    identifier.front() == '0') {
                    return false;
                }
                identifiers.emplace_back(identifier);
                if (dot == std::string_view::npos) {
                    return true;
                }
                start = dot + 1;
            }
        }

    }

    std::optional<ReleaseVersion> ReleaseVersionParser::parse(std::string_view text) const {
        if (!text.empty() && text.front() == 'v') {
            text.remove_prefix(1);
        }
        const size_t plus = text.find('+');
        std::string_view withoutBuild = text.substr(0, plus);
        if (plus != std::string_view::npos) {
            std::vector<std::string> buildIdentifiers;
            if (!readIdentifiers(text.substr(plus + 1), false, buildIdentifiers)) {
                return std::nullopt;
            }
        }
        const size_t minus = withoutBuild.find('-');
        const std::string_view core = withoutBuild.substr(0, minus);
        ReleaseVersion releaseVersion;
        if (minus != std::string_view::npos &&
            !readIdentifiers(withoutBuild.substr(minus + 1), true, releaseVersion.preRelease)) {
            return std::nullopt;
        }
        const size_t firstDot = core.find('.');
        if (firstDot == std::string_view::npos) {
            return std::nullopt;
        }
        const size_t secondDot = core.find('.', firstDot + 1);
        if (secondDot == std::string_view::npos || core.find('.', secondDot + 1) != std::string_view::npos) {
            return std::nullopt;
        }
        const std::optional<std::uint64_t> majorNumber = numberOf(core.substr(0, firstDot));
        const std::optional<std::uint64_t> minorNumber = numberOf(core.substr(firstDot + 1, secondDot - firstDot - 1));
        const std::optional<std::uint64_t> patchNumber = numberOf(core.substr(secondDot + 1));
        if (!majorNumber || !minorNumber || !patchNumber) {
            return std::nullopt;
        }
        releaseVersion.majorNumber = *majorNumber;
        releaseVersion.minorNumber = *minorNumber;
        releaseVersion.patchNumber = *patchNumber;
        return releaseVersion;
    }

}
