#include "end_map/format_version_probe.h"

#include "deserialized_database.h"
#include "end_map/format.h"
#include "minimum_end_version_column.h"

#include <exception>

namespace end_map {

    std::optional<std::int64_t> FormatVersionProbe::fileVersion(std::string_view bytes) const {
        if (bytes.size() < 100 || !bytes.starts_with(Format::sqliteHeaderMagic)) {
            return std::nullopt;
        }
        if (this->bigEndian(bytes, 68) != std::uint32_t(Format::applicationId)) {
            return std::nullopt;
        }
        return std::int64_t(this->bigEndian(bytes, 60));
    }

    bool FormatVersionProbe::isOfNewerEnd(std::string_view bytes) const {
        const std::optional<std::int64_t> version = this->fileVersion(bytes);
        return version.has_value() && *version > Format::version;
    }

    std::optional<std::string> FormatVersionProbe::minimumEndVersion(std::string_view bytes) const {
        if (!this->fileVersion(bytes).has_value()) {
            return std::nullopt;
        }
        const ReadLimits readLimits;
        if (bytes.size() > readLimits.maximumFileSize) {
            return std::nullopt;
        }
        std::string fileBytes(bytes);
        std::optional<std::string> minimumEndVersion;
        try {
            openDeserializedDatabase(fileBytes, readLimits, [&](auto&, sqlite3& connection) {
                const MinimumEndVersionColumn minimumEndVersionColumn;
                minimumEndVersion = minimumEndVersionColumn.read(connection);
                return std::optional<ReadError>();
            });
        } catch (const std::exception&) {
            return std::nullopt;
        }
        return minimumEndVersion;
    }

    std::uint32_t FormatVersionProbe::bigEndian(std::string_view bytes, std::size_t offset) const {
        std::uint32_t value = 0;
        for (std::size_t index = 0; index < 4; ++index) {
            value = (value << 8) | std::uint8_t(bytes.at(offset + index));
        }
        return value;
    }
}
