#include "end_map/format_version_probe.h"

#include "end_map/format.h"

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

    std::uint32_t FormatVersionProbe::bigEndian(std::string_view bytes, std::size_t offset) const {
        std::uint32_t value = 0;
        for (std::size_t index = 0; index < 4; ++index) {
            value = (value << 8) | std::uint8_t(bytes.at(offset + index));
        }
        return value;
    }
}
