#include "end_links/map_manifest_parser.h"

#include "end_links/map_name_rules.h"

#include <nlohmann/json.hpp>

namespace end_links {

    namespace {

        constexpr std::size_t maximumTextLength = 128;

        std::optional<std::string> textOf(const nlohmann::json& json, std::string_view key) {
            const auto found = json.find(key);
            if (found == json.end() || !found->is_string()) {
                return std::nullopt;
            }
            std::string text = found->get<std::string>();
            if (text.empty() || text.size() > maximumTextLength) {
                return std::nullopt;
            }
            return text;
        }

    }

    std::optional<MapManifest> MapManifestParser::parse(std::string_view json, const MapLink& mapLink) const {
        const nlohmann::json document = nlohmann::json::parse(json, nullptr, false);
        if (document.is_discarded() || !document.is_object()) {
            return std::nullopt;
        }
        const auto format = document.find("format");
        if (format == document.end() || !format->is_number_integer() || format->get<std::int64_t>() != 1) {
            return std::nullopt;
        }
        const auto size = document.find("size");
        if (size == document.end() || !size->is_number_unsigned()) {
            return std::nullopt;
        }
        const std::optional<std::string> owner = textOf(document, "owner");
        const std::optional<std::string> map = textOf(document, "map");
        const std::optional<std::string> title = textOf(document, "title");
        const std::optional<std::string> version = textOf(document, "version");
        const std::optional<std::string> file = textOf(document, "file");
        const std::optional<std::string> installName = textOf(document, "install_name");
        const std::optional<std::string> sha256 = textOf(document, "sha256");
        if (!owner || !map || !title || !version || !file || !installName || !sha256) {
            return std::nullopt;
        }
        const MapNameRules mapNameRules;
        if (*owner != mapLink.owner || *map != mapLink.map || !mapNameRules.isFileName(*file) ||
            !mapNameRules.isInstallName(*installName) || !mapNameRules.isSha256(*sha256)) {
            return std::nullopt;
        }
        const std::uint64_t bytes = size->get<std::uint64_t>();
        if (bytes == 0 || bytes > maximumSize) {
            return std::nullopt;
        }
        return MapManifest{*owner, *map, *title, *version, *file, *installName, bytes, *sha256};
    }

}
