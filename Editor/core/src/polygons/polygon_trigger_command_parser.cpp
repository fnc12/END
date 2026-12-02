#include "polygons/polygon_trigger_command_parser.h"

#include <charconv>

namespace end_editor {

    namespace {
        // The tab separated arguments; the last one a command reads is the rest of the text.
        std::vector<std::string_view> splitArguments(std::string_view text, std::size_t count) {
            std::vector<std::string_view> arguments;
            arguments.reserve(count);
            while (arguments.size() + 1 < count) {
                const auto tab = text.find('\t');
                if (tab == std::string_view::npos) {
                    break;
                }
                arguments.push_back(text.substr(0, tab));
                text.remove_prefix(tab + 1);
            }
            arguments.push_back(text);
            return arguments;
        }

        commands::Error error(std::string_view code, std::string note) {
            return commands::Error{std::string(code), std::move(note), std::nullopt, {}};
        }

        commands::Error missing(std::string_view name, std::string_view what) {
            return error("error:missing_argument", std::string(name) + ": missing " + std::string(what));
        }

        commands::Error bad(std::string_view name, std::string_view what) {
            return error("error:bad_argument", std::string(name) + ": " + std::string(what));
        }
    }

    bool PolygonTriggerCommandParser::handles(std::string_view name) const {
        return name.substr(0, 8) == "polygon." || name == "placement.polygon";
    }

    std::optional<std::int32_t> PolygonTriggerCommandParser::parseId(std::string_view text) const {
        std::int32_t id = 0;
        const auto end = text.data() + text.size();
        const auto [last, failure] = std::from_chars(text.data(), end, id);
        if (text.empty() || failure != std::errc() || last != end) {
            return std::nullopt;
        }
        return id;
    }

    std::optional<int> PolygonTriggerCommandParser::parseIndex(std::string_view text) const {
        const auto index = this->parseId(text);
        if (!index || *index < 0) {
            return std::nullopt;
        }
        return *index;
    }

    std::optional<std::vector<PolygonPoint>> PolygonTriggerCommandParser::parsePoints(std::string_view text) const {
        std::vector<PolygonPoint> polygonPoints;
        while (!text.empty()) {
            const auto semicolon = text.find(';');
            const auto point = text.substr(0, semicolon);
            text.remove_prefix(semicolon == std::string_view::npos ? text.size() : semicolon + 1);
            if (point.empty()) {
                continue;
            }
            const auto comma = point.find(',');
            if (comma == std::string_view::npos) {
                return std::nullopt;
            }
            const auto x = commands::parseNumber(point.substr(0, comma));
            const auto y = commands::parseNumber(point.substr(comma + 1));
            if (!x || !y) {
                return std::nullopt;
            }
            polygonPoints.push_back(PolygonPoint{float(*x), float(*y)});
        }
        return polygonPoints;
    }

    std::variant<PolygonTriggerEdit, commands::Error> PolygonTriggerCommandParser::parse(std::string_view name,
                                                                                         std::string_view text) const {
        if (name == "placement.polygon") {
            return PolygonTriggerEdit{UsePolygonTriggerTool{}};
        }
        if (name == "polygon.close") {
            return PolygonTriggerEdit{ClosePolygonTrigger{}};
        }
        if (name == "polygon.show") {
            if (text != "1" && text != "0") {
                return bad(name, "1 shows the layer, 0 hides it");
            }
            return PolygonTriggerEdit{ShowPolygonTriggers{text == "1"}};
        }
        if (name == "polygon.select") {
            const auto arguments = splitArguments(text, 2);
            SelectPolygonTrigger selectPolygonTrigger;
            if (arguments.at(0).empty()) {
                return PolygonTriggerEdit{selectPolygonTrigger};
            }
            selectPolygonTrigger.id = this->parseId(arguments.at(0));
            if (!selectPolygonTrigger.id) {
                return bad(name, "a polygon trigger id is a whole number");
            }
            if (arguments.size() > 1 && !arguments.at(1).empty()) {
                const auto point = this->parseIndex(arguments.at(1));
                if (!point) {
                    return bad(name, "a point index is a whole number from 0");
                }
                selectPolygonTrigger.point = *point;
            }
            return PolygonTriggerEdit{selectPolygonTrigger};
        }
        if (name == "polygon.create") {
            const auto arguments = splitArguments(text, 2);
            if (arguments.size() < 2) {
                return missing(name, "points (x,y;x,y;x,y)");
            }
            auto polygonPoints = this->parsePoints(arguments.at(1));
            if (!polygonPoints) {
                return bad(name, "points are x,y pairs separated by ; (\"100,200;300,200;300,400\")");
            }
            return PolygonTriggerEdit{CreatePolygonTrigger{std::string(arguments.at(0)), std::move(*polygonPoints)}};
        }
        // The others name a polygon trigger by its id first.
        const auto arguments = splitArguments(text, 4);
        if (arguments.at(0).empty()) {
            return missing(name, "polygon trigger id");
        }
        const auto id = this->parseId(arguments.at(0));
        if (!id) {
            return bad(name, "a polygon trigger id is a whole number");
        }
        const auto argument = [&](std::size_t index) {
            return index < arguments.size() ? arguments.at(index) : std::string_view();
        };
        if (name == "polygon.delete") {
            return PolygonTriggerEdit{DeletePolygonTrigger{*id}};
        }
        if (name == "polygon.rename") {
            if (arguments.size() < 2) {
                return missing(name, "name");
            }
            // The rest of the text is the name (a name has no tab: splitArguments(2)).
            const auto rest = splitArguments(text, 2);
            return PolygonTriggerEdit{RenamePolygonTrigger{*id, std::string(rest.at(1))}};
        }
        if (name == "polygon.points") {
            const auto rest = splitArguments(text, 2);
            std::optional<std::vector<PolygonPoint>> polygonPoints;
            if (rest.size() > 1) {
                polygonPoints = this->parsePoints(rest.at(1));
            }
            if (!polygonPoints) {
                return bad(name, "points are x,y pairs separated by ; (\"100,200;300,200;300,400\")");
            }
            return PolygonTriggerEdit{SetPolygonTriggerPoints{*id, std::move(*polygonPoints)}};
        }
        if (name == "polygon.move") {
            const auto x = commands::parseNumber(argument(1));
            const auto y = commands::parseNumber(argument(2));
            if (!x || !y) {
                return bad(name, "the offset is two numbers, dx and dy");
            }
            return PolygonTriggerEdit{MovePolygonTrigger{*id, PolygonPoint{float(*x), float(*y)}}};
        }
        if (name == "polygon.delete_point" || name == "polygon.move_point" || name == "polygon.insert_point") {
            const auto index = this->parseIndex(argument(1));
            if (!index) {
                return bad(name, "a point index is a whole number from 0");
            }
            if (name == "polygon.delete_point") {
                return PolygonTriggerEdit{DeletePolygonTriggerPoint{*id, *index}};
            }
            const auto x = commands::parseNumber(argument(2));
            const auto y = commands::parseNumber(argument(3));
            if (!x || !y) {
                return bad(name, "the point is two numbers, x and y");
            }
            if (name == "polygon.move_point") {
                return PolygonTriggerEdit{MovePolygonTriggerPoint{*id, *index, PolygonPoint{float(*x), float(*y)}}};
            }
            return PolygonTriggerEdit{InsertPolygonTriggerPoint{*id, *index, PolygonPoint{float(*x), float(*y)}}};
        }
        return error("error:unknown_command", std::string(name) + ": no such command");
    }
}
