#include "end_links/map_link_parser.h"

#include "end_links/map_name_rules.h"

#include <array>

namespace end_links {

    namespace {

        constexpr std::size_t maximumLinkLength = 512;

        constexpr std::string_view scheme{"endrts:"};

        bool equalsIgnoringCase(std::string_view left, std::string_view right) {
            if (left.size() != right.size()) {
                return false;
            }
            for (std::size_t index = 0; index < left.size(); ++index) {
                char leftCharacter = left.at(index);
                char rightCharacter = right.at(index);
                if (leftCharacter >= 'A' && leftCharacter <= 'Z') {
                    leftCharacter = char(leftCharacter - 'A' + 'a');
                }
                if (rightCharacter >= 'A' && rightCharacter <= 'Z') {
                    rightCharacter = char(rightCharacter - 'A' + 'a');
                }
                if (leftCharacter != rightCharacter) {
                    return false;
                }
            }
            return true;
        }

        // The query's "mode": skirmish when absent; nothing for another value or a mode given twice.
        std::optional<MapLinkMode> modeOf(std::string_view query) {
            std::optional<MapLinkMode> mode;
            while (!query.empty()) {
                const std::size_t ampersand = query.find('&');
                const std::string_view parameter = query.substr(0, ampersand);
                query = ampersand == std::string_view::npos ? std::string_view() : query.substr(ampersand + 1);
                const std::size_t equals = parameter.find('=');
                const std::string_view name = parameter.substr(0, equals);
                if (name != "mode") {
                    continue;
                }
                if (mode.has_value() || equals == std::string_view::npos) {
                    return std::nullopt;
                }
                const std::string_view value = parameter.substr(equals + 1);
                if (value == "skirmish") {
                    mode = MapLinkMode::skirmish;
                } else if (value == "online") {
                    mode = MapLinkMode::online;
                } else {
                    return std::nullopt;
                }
            }
            return mode.value_or(MapLinkMode::skirmish);
        }

    }

    bool MapLinkParser::isGameLink(std::string_view text) const {
        return text.size() >= scheme.size() && equalsIgnoringCase(text.substr(0, scheme.size()), scheme);
    }

    std::optional<MapLink> MapLinkParser::parse(std::string_view link) const {
        if (link.size() > maximumLinkLength || !this->isGameLink(link)) {
            return std::nullopt;
        }
        std::string_view rest = link.substr(scheme.size());
        if (!rest.starts_with("//") || rest.find('#') != std::string_view::npos) {
            return std::nullopt;
        }
        rest.remove_prefix(2);
        std::string_view query;
        const std::size_t questionMark = rest.find('?');
        if (questionMark != std::string_view::npos) {
            query = rest.substr(questionMark + 1);
            rest = rest.substr(0, questionMark);
        }
        if (rest.ends_with('/')) {
            rest.remove_suffix(1);
        }
        // map/<owner>/<map>: exactly three parts.
        std::array<std::string_view, 3> parts;
        for (std::size_t index = 0; index < parts.size(); ++index) {
            const std::size_t slash = rest.find('/');
            if ((slash == std::string_view::npos) != (index + 1 == parts.size())) {
                return std::nullopt;
            }
            parts.at(index) = rest.substr(0, slash);
            rest = slash == std::string_view::npos ? std::string_view() : rest.substr(slash + 1);
        }
        const MapNameRules mapNameRules;
        if (!equalsIgnoringCase(parts.at(0), "map") || !mapNameRules.isName(parts.at(1)) || !mapNameRules.isName(parts.at(2))) {
            return std::nullopt;
        }
        const std::optional<MapLinkMode> mode = modeOf(query);
        if (!mode.has_value()) {
            return std::nullopt;
        }
        return MapLink{std::string(parts.at(1)), std::string(parts.at(2)), *mode};
    }

}
