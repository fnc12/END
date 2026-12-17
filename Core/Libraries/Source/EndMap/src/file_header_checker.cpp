#include "file_header_checker.h"

#include "end_map/format.h"

#include <cstdint>
#include <string>

namespace end_map {

    namespace {
        std::uint32_t bigEndian(std::string_view bytes, std::size_t offset, std::size_t length) {
            std::uint32_t value = 0;
            for (std::size_t index = 0; index < length; ++index) {
                value = (value << 8) | std::uint8_t(bytes.at(offset + index));
            }
            return value;
        }
    }

    std::optional<ReadError> FileHeaderChecker::check(std::string_view bytes, const ReadLimits& readLimits) const {
        if (bytes.size() > readLimits.maximumFileSize) {
            return ReadError{ReadErrorKind::fileTooLarge,
                             "the file is " + std::to_string(bytes.size()) + " bytes, more than " +
                                 std::to_string(readLimits.maximumFileSize)};
        }
        if (bytes.size() < 100 || !bytes.starts_with(Format::sqliteHeaderMagic)) {
            return ReadError{ReadErrorKind::badHeader, "not an SQLite database"};
        }
        if (bigEndian(bytes, 16, 2) != std::uint32_t(Format::pageSize)) {
            return ReadError{ReadErrorKind::badHeader,
                             "page size " + std::to_string(bigEndian(bytes, 16, 2)) + ", not " +
                                 std::to_string(Format::pageSize)};
        }
        if (bytes.size() % std::size_t(Format::pageSize) != 0) {
            return ReadError{ReadErrorKind::badHeader, "the file is not a whole number of pages"};
        }
        // File format write and read versions: 1 is a rollback journal, 2 WAL.
        if (std::uint8_t(bytes.at(18)) != 1 || std::uint8_t(bytes.at(19)) != 1) {
            return ReadError{ReadErrorKind::badHeader, "not a rollback journal database (WAL or unknown)"};
        }
        const auto applicationId = bigEndian(bytes, 68, 4);
        if (applicationId != std::uint32_t(Format::applicationId)) {
            return ReadError{ReadErrorKind::wrongApplicationId,
                             "not an END map (application id " + std::to_string(applicationId) + ")"};
        }
        const auto userVersion = bigEndian(bytes, 60, 4);
        // END @feature fnc12 17/12/2026 Every version from Format::firstVersion to Format::version; a newer one is a
        // map of a newer END (FormatVersionRule), a version 0 is not an END map file.
        if (userVersion < std::uint32_t(Format::firstVersion) || userVersion > std::uint32_t(Format::version)) {
            return ReadError{ReadErrorKind::unsupportedVersion,
                             "END map format version " + std::to_string(userVersion) + ", this build reads " +
                                 std::to_string(Format::firstVersion) + " to " + std::to_string(Format::version)};
        }
        return std::nullopt;
    }
}
