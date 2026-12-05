#include "terrain/terrain_shape_parser.h"

#include "commands.h"

#include <algorithm>
#include <cmath>

namespace end_editor {

    namespace {
        // Positions the engine's maps can have: 8192 samples of 10 world units, on either side of the
        // playable area's corner.
        constexpr double farthest = 8192 * 10;

        bool plausible(double value) {
            return std::abs(value) <= farthest;
        }
    }

    std::optional<std::vector<double>> TerrainShapeParser::parseNumbers(std::string_view text) const {
        std::vector<double> numbers;
        while (true) {
            const auto comma = text.find(',');
            const auto number = commands::parseNumber(text.substr(0, comma));
            if (!number || !plausible(*number)) {
                return std::nullopt;
            }
            numbers.push_back(*number);
            if (comma == std::string_view::npos) {
                break;
            }
            text.remove_prefix(comma + 1);
        }
        return numbers;
    }

    std::optional<TerrainShape> TerrainShapeParser::parse(std::string_view text) const {
        const auto colon = text.find(':');
        if (colon == std::string_view::npos) {
            return std::nullopt;
        }
        const auto kind = text.substr(0, colon);
        text.remove_prefix(colon + 1);
        if (kind == "disc") {
            const auto numbers = this->parseNumbers(text);
            if (!numbers || numbers->size() != 3 || numbers->at(2) <= 0) {
                return std::nullopt;
            }
            return TerrainShape{ShapeDisc{float(numbers->at(0)), float(numbers->at(1)), float(numbers->at(2))}};
        }
        if (kind == "rect") {
            const auto numbers = this->parseNumbers(text);
            if (!numbers || numbers->size() != 4) {
                return std::nullopt;
            }
            return TerrainShape{ShapeRectangle{float(std::min(numbers->at(0), numbers->at(2))),
                                               float(std::min(numbers->at(1), numbers->at(3))),
                                               float(std::max(numbers->at(0), numbers->at(2))),
                                               float(std::max(numbers->at(1), numbers->at(3)))}};
        }
        if (kind != "polygon" && kind != "path") {
            return std::nullopt;
        }
        std::optional<float> width;
        std::vector<PolygonPoint> polygonPoints;
        while (!text.empty()) {
            const auto semicolon = text.find(';');
            const auto part = text.substr(0, semicolon);
            text.remove_prefix(semicolon == std::string_view::npos ? text.size() : semicolon + 1);
            if (part.empty()) {
                continue;
            }
            if (kind == "path" && !width) {
                const auto number = commands::parseNumber(part);
                if (!number || *number <= 0 || !plausible(*number)) {
                    return std::nullopt;
                }
                width = float(*number);
                continue;
            }
            const auto numbers = this->parseNumbers(part);
            if (!numbers || numbers->size() != 2) {
                return std::nullopt;
            }
            polygonPoints.push_back(PolygonPoint{float(numbers->at(0)), float(numbers->at(1))});
        }
        if (kind == "polygon") {
            if (polygonPoints.size() < 3) {
                return std::nullopt;
            }
            return TerrainShape{ShapePolygon{std::move(polygonPoints)}};
        }
        if (!width || polygonPoints.size() < 2) {
            return std::nullopt;
        }
        return TerrainShape{ShapePath{*width, std::move(polygonPoints)}};
    }
}
