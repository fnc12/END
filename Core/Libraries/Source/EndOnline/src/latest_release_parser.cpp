#include "end_online/latest_release_parser.h"

#include "end_online/release_version_parser.h"

#include <nlohmann/json.hpp>

namespace end_online {

    namespace {

        // The text of a string field; nothing when the field is missing or null, and also when it is not a string
        // (`wrongType` then says the file is wrong).
        std::optional<std::string> textOf(const nlohmann::json& json, const char* name, bool& wrongType) {
            const auto field = json.find(name);
            if (field == json.end() || field->is_null()) {
                return std::nullopt;
            }
            if (!field->is_string()) {
                wrongType = true;
                return std::nullopt;
            }
            return field->get<std::string>();
        }

        bool isHexDigits(std::string_view text) {
            for (const char character: text) {
                const bool digit = character >= '0' && character <= '9';
                const bool letter = (character >= 'a' && character <= 'f') || (character >= 'A' && character <= 'F');
                if (!digit && !letter) {
                    return false;
                }
            }
            return true;
        }

        // An https link with a host and nothing a browser or a shell could take for something else.
        bool isDownloadLink(std::string_view url) {
            constexpr std::string_view scheme = "https://";
            if (url.size() <= scheme.size() || url.size() > 512 || url.substr(0, scheme.size()) != scheme) {
                return false;
            }
            if (url.at(scheme.size()) == '/') {
                return false;
            }
            for (const char character: url) {
                if (static_cast<unsigned char>(character) <= ' ' || static_cast<unsigned char>(character) >= 0x7F ||
                    character == '"' || character == '\\' || character == '<' || character == '>') {
                    return false;
                }
            }
            return true;
        }

    }

    std::optional<LatestRelease> LatestReleaseParser::parse(std::string_view body) const {
        const nlohmann::json json = nlohmann::json::parse(body, nullptr, false);
        if (json.is_discarded() || !json.is_object()) {
            return std::nullopt;
        }
        bool wrongType = false;
        const std::optional<std::string> versionText = textOf(json, "version", wrongType);
        const std::optional<std::string> url = textOf(json, "url", wrongType);
        const std::optional<std::string> commit = textOf(json, "commit", wrongType);
        const std::optional<std::string> date = textOf(json, "date", wrongType);
        if (wrongType || !versionText || !url || !isDownloadLink(*url)) {
            return std::nullopt;
        }
        const std::optional<ReleaseVersion> version = ReleaseVersionParser().parse(*versionText);
        if (!version || versionText->size() > 64) {
            return std::nullopt;
        }
        if (commit && (commit->size() > 64 || !isHexDigits(*commit))) {
            return std::nullopt;
        }
        if (date && date->size() > 64) {
            return std::nullopt;
        }
        LatestRelease latestRelease;
        latestRelease.version = *version;
        latestRelease.versionText = *versionText;
        latestRelease.url = *url;
        latestRelease.commit = commit.value_or(std::string());
        latestRelease.date = date.value_or(std::string());
        return latestRelease;
    }

}
