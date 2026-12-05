#include "water/water_command_parser.h"

#include "map_file.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // The highest ground of a height map: 255 steps of MAP_HEIGHT_SCALE (WHM.h K_MAX_HEIGHT);
        // WorldBuilder's water height slider ends there too.
        constexpr float highestHeight = 255 * mapHeightScale;

        commands::Error error(std::string_view code, std::string note) {
            return commands::Error{std::string(code), std::move(note), std::nullopt, {}};
        }

        commands::Error missing(std::string_view name, std::string_view what) {
            return error("error:missing_argument", std::string(name) + ": missing " + std::string(what));
        }

        commands::Error bad(std::string_view name, std::string_view what) {
            return error("error:bad_argument", std::string(name) + ": " + std::string(what));
        }

        commands::Error badHeight(std::string_view name) {
            return bad(name, "a height is a number of world units from 0 to 159.375");
        }
    }

    bool WaterCommandParser::handles(std::string_view name) const {
        return name.substr(0, 6) == "water." || name == "terrain.tool";
    }

    std::optional<float> WaterCommandParser::parseHeight(std::string_view text) const {
        const auto height = commands::parseNumber(text);
        if (!height || *height < 0 || *height > double(highestHeight)) {
            return std::nullopt;
        }
        return float(*height);
    }

    std::optional<PolygonPoint> WaterCommandParser::parsePoint(std::string_view text) const {
        const auto comma = text.find(',');
        if (comma == std::string_view::npos) {
            return std::nullopt;
        }
        const auto x = commands::parseNumber(text.substr(0, comma));
        const auto y = commands::parseNumber(text.substr(comma + 1));
        if (!x || !y) {
            return std::nullopt;
        }
        return PolygonPoint{float(*x), float(*y)};
    }

    std::optional<std::vector<PolygonPoint>> WaterCommandParser::parseOutline(std::string_view text) const {
        std::vector<PolygonPoint> polygonPoints;
        if (text.substr(0, 5) == "rect:") {
            text.remove_prefix(5);
            std::vector<double> values;
            while (!text.empty() && values.size() < 5) {
                const auto comma = text.find(',');
                const auto value = commands::parseNumber(text.substr(0, comma));
                if (!value) {
                    return std::nullopt;
                }
                values.push_back(*value);
                text.remove_prefix(comma == std::string_view::npos ? text.size() : comma + 1);
            }
            if (values.size() != 4 || values.at(0) == values.at(2) || values.at(1) == values.at(3)) {
                return std::nullopt;
            }
            // Counterclockwise from the lower left corner.
            const auto x0 = float(std::min(values.at(0), values.at(2)));
            const auto y0 = float(std::min(values.at(1), values.at(3)));
            const auto x1 = float(std::max(values.at(0), values.at(2)));
            const auto y1 = float(std::max(values.at(1), values.at(3)));
            return std::vector<PolygonPoint>{PolygonPoint{x0, y0},
                                             PolygonPoint{x1, y0},
                                             PolygonPoint{x1, y1},
                                             PolygonPoint{x0, y1}};
        }
        if (text.substr(0, 8) != "polygon:") {
            return std::nullopt;
        }
        text.remove_prefix(8);
        while (!text.empty()) {
            const auto semicolon = text.find(';');
            const auto point = text.substr(0, semicolon);
            text.remove_prefix(semicolon == std::string_view::npos ? text.size() : semicolon + 1);
            if (point.empty()) {
                continue;
            }
            const auto polygonPoint = this->parsePoint(point);
            if (!polygonPoint) {
                return std::nullopt;
            }
            polygonPoints.push_back(*polygonPoint);
        }
        return polygonPoints;
    }

    std::variant<WaterEdit, commands::Error>
    WaterCommandParser::parse(std::string_view name, const commands::CommandArguments& arguments) const {
        if (name == "terrain.tool") {
            const auto tool = arguments.rest(0);
            if (tool.empty()) {
                return missing(name, "tool");
            }
            if (tool != "water") {
                return bad(name,
                           "the terrain tools so far: raise, lower, plateau, smooth, ramp and water (paint, fill, "
                           "eyedropper, cliff_texture and passability come with the later terrain phases)");
            }
            return WaterEdit{UseWaterTool{}};
        }
        if (name == "water.mode") {
            const auto mode = arguments.rest(0);
            if (mode == "area") {
                return WaterEdit{ChooseWaterToolMode{WaterToolMode::area}};
            }
            if (mode == "fill") {
                return WaterEdit{ChooseWaterToolMode{WaterToolMode::fill}};
            }
            return bad(name,
                       "the mode is area (right-click the points) or fill (trace where the water meets the "
                       "ground)");
        }
        if (name == "water.tool_height") {
            const auto height = this->parseHeight(arguments.rest(0));
            if (!height) {
                return badHeight(name);
            }
            return WaterEdit{SetWaterToolHeight{*height}};
        }
        if (name == "water.area") {
            if (arguments.size() < 3) {
                return missing(name, "name, height and outline (polygon:x,y;x,y;x,y or rect:x0,y0,x1,y1)");
            }
            const auto height = this->parseHeight(arguments[1]);
            if (!height) {
                return badHeight(name);
            }
            auto polygonPoints = this->parseOutline(arguments.rest(2));
            if (!polygonPoints) {
                return bad(name, "the outline is polygon:x,y;x,y;x,y... or rect:x0,y0,x1,y1 (world units)");
            }
            return WaterEdit{SetWaterArea{std::string(arguments[0]), *height, std::move(*polygonPoints)}};
        }
        if (name == "water.fill") {
            if (arguments.size() < 3) {
                return missing(name, "name, point (x,y) and height");
            }
            const auto polygonPoint = this->parsePoint(arguments[1]);
            if (!polygonPoint) {
                return bad(name, "the point is x,y (world units)");
            }
            const auto height = this->parseHeight(arguments[2]);
            if (!height) {
                return badHeight(name);
            }
            FillWaterArea fillWaterArea{std::string(arguments[0]), *polygonPoint, *height};
            if (!arguments.rest(3).empty()) {
                const auto spacing = commands::parseNumber(arguments.rest(3));
                if (!spacing || *spacing < 1 || *spacing > 10000) {
                    return bad(name, "the spacing of the points is a number of world units from 1 to 10000");
                }
                fillWaterArea.spacing = float(*spacing);
            }
            return WaterEdit{std::move(fillWaterArea)};
        }
        if (name == "water.height") {
            if (arguments.size() < 2) {
                return missing(name, "name and height");
            }
            const auto height = this->parseHeight(arguments[1]);
            if (!height) {
                return badHeight(name);
            }
            return WaterEdit{SetWaterHeight{std::string(arguments[0]), *height}};
        }
        return error("error:unknown_command", std::string(name) + ": no such command");
    }
}
