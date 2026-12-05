#include "heights/height_command_parser.h"

#include "map_file.h"
#include "terrain/terrain_shape_parser.h"

#include <cmath>

namespace end_editor {

    namespace {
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

        constexpr std::string_view shapeHelp =
            "the shape is disc:x,y,radius, rect:x0,y0,x1,y1, polygon:x,y;x,y;x,y... or path:width;x,y;x,y... (world "
            "units)";

        std::optional<HeightTool> heightToolNamed(std::string_view name) {
            if (name == "raise") {
                return HeightTool::raise;
            }
            if (name == "lower") {
                return HeightTool::lower;
            }
            if (name == "plateau") {
                return HeightTool::plateau;
            }
            if (name == "smooth") {
                return HeightTool::smooth;
            }
            if (name == "ramp") {
                return HeightTool::ramp;
            }
            return std::nullopt;
        }

        std::optional<double> numberWithin(std::string_view text, double lowest, double highest) {
            const auto number = commands::parseNumber(text);
            if (!number || *number < lowest || *number > highest) {
                return std::nullopt;
            }
            return number;
        }
    }

    bool HeightCommandParser::handles(std::string_view name, const commands::CommandArguments& arguments) const {
        if (name == "terrain.tool") {
            return heightToolNamed(arguments.rest(0)).has_value();
        }
        return name == "terrain.brush" || name == "terrain.strength" || name == "terrain.target" ||
               name == "terrain.smoothing" || name == "terrain.ramp_width" || name == "terrain.height" ||
               name == "terrain.smooth" || name == "terrain.ramp" || name == "terrain.heights";
    }

    std::optional<float> HeightCommandParser::parseHeight(std::string_view text) const {
        const auto height = numberWithin(text, 0, double(highestHeight));
        if (!height) {
            return std::nullopt;
        }
        return float(*height);
    }

    std::optional<RampEnd> HeightCommandParser::parseRampEnd(std::string_view text) const {
        const auto numbers = TerrainShapeParser().parseNumbers(text);
        if (!numbers || numbers->size() < 2 || numbers->size() > 3) {
            return std::nullopt;
        }
        RampEnd rampEnd{float(numbers->at(0)), float(numbers->at(1)), std::nullopt};
        if (numbers->size() == 3) {
            if (numbers->at(2) < 0 || numbers->at(2) > double(highestHeight)) {
                return std::nullopt;
            }
            rampEnd.z = float(numbers->at(2));
        }
        return rampEnd;
    }

    std::variant<HeightEdit, commands::Error>
    HeightCommandParser::parse(std::string_view name, const commands::CommandArguments& arguments) const {
        if (name == "terrain.tool") {
            const auto heightTool = heightToolNamed(arguments.rest(0));
            if (!heightTool) {
                return bad(name, "the height tools are raise, lower, plateau, smooth and ramp");
            }
            return HeightEdit{UseHeightTool{*heightTool}};
        }
        if (name == "terrain.brush") {
            if (arguments.size() < 3) {
                return missing(name, "shape (round or square), width and feather (world units)");
            }
            SetHeightBrush setHeightBrush;
            if (arguments[0] == "round") {
                setHeightBrush.brushShape = BrushShape::round;
            } else if (arguments[0] == "square") {
                setHeightBrush.brushShape = BrushShape::square;
            } else {
                return bad(name, "the brush is round or square");
            }
            const auto width = numberWithin(arguments[1], 5, 515);
            if (!width) {
                return bad(name, "the width is 10 to 510 world units (1 to 51 samples of 10)");
            }
            const auto feather = numberWithin(arguments.rest(2), 0, 204);
            if (!feather) {
                return bad(name, "the feather is 0 to 200 world units (0 to 20 samples of 10)");
            }
            setHeightBrush.width = float(*width);
            setHeightBrush.feather = float(*feather);
            return HeightEdit{setHeightBrush};
        }
        if (name == "terrain.strength") {
            const auto strength = numberWithin(arguments.rest(0), 0.3125, 13.4375);
            if (!strength) {
                return bad(name, "the strength is 0.625 to 13.125 world units (1 to 21 steps of 0.625)");
            }
            return HeightEdit{SetHeightStrength{float(*strength)}};
        }
        if (name == "terrain.target") {
            const auto height = this->parseHeight(arguments.rest(0));
            if (!height) {
                return bad(name, "a height is a number of world units from 0 to 159.375");
            }
            return HeightEdit{SetHeightTarget{*height}};
        }
        if (name == "terrain.smoothing") {
            const auto rate = numberWithin(arguments[0], 1, 10);
            if (!rate || std::floor(*rate) != *rate) {
                return bad(name, "the rate is a whole number from 1 to 10");
            }
            SetSmoothing setSmoothing{std::int32_t(*rate), 1};
            if (!arguments.rest(1).empty()) {
                const auto radius = numberWithin(arguments.rest(1), 1, 5);
                if (!radius || std::floor(*radius) != *radius) {
                    return bad(name, "the radius is a whole number of samples from 1 to 5");
                }
                setSmoothing.radius = std::int32_t(*radius);
            }
            return HeightEdit{setSmoothing};
        }
        if (name == "terrain.ramp_width") {
            const auto width = numberWithin(arguments.rest(0), 1, 1000);
            if (!width) {
                return bad(name, "the ramp's width is 1 to 1000 world units");
            }
            return HeightEdit{SetRampWidth{float(*width)}};
        }
        if (name == "terrain.height") {
            if (arguments.size() < 3) {
                return missing(name, "shape, mode (set, raise, lower, at_least, at_most) and value");
            }
            auto terrainShape = TerrainShapeParser().parse(arguments[0]);
            if (!terrainShape) {
                return bad(name, shapeHelp);
            }
            ShapeHeight shapeHeight;
            shapeHeight.terrainShape = std::move(*terrainShape);
            const auto mode = arguments[1];
            if (mode == "set") {
                shapeHeight.heightMode = HeightMode::set;
            } else if (mode == "raise") {
                shapeHeight.heightMode = HeightMode::raise;
            } else if (mode == "lower") {
                shapeHeight.heightMode = HeightMode::lower;
            } else if (mode == "at_least") {
                shapeHeight.heightMode = HeightMode::atLeast;
            } else if (mode == "at_most") {
                shapeHeight.heightMode = HeightMode::atMost;
            } else {
                return bad(name, "the mode is set, raise, lower, at_least or at_most");
            }
            const auto value = this->parseHeight(arguments[2]);
            if (!value) {
                return bad(name, "the value is a number of world units from 0 to 159.375");
            }
            shapeHeight.value = *value;
            if (!arguments.rest(3).empty()) {
                const auto feather = numberWithin(arguments.rest(3), 0, 10000);
                if (!feather) {
                    return bad(name, "the feather is 0 to 10000 world units");
                }
                shapeHeight.feather = float(*feather);
            }
            return HeightEdit{std::move(shapeHeight)};
        }
        if (name == "terrain.smooth") {
            if (arguments.size() < 2) {
                return missing(name, "shape and strength (0 to 1)");
            }
            auto terrainShape = TerrainShapeParser().parse(arguments[0]);
            if (!terrainShape) {
                return bad(name, shapeHelp);
            }
            const auto strength = numberWithin(arguments[1], 0, 1);
            if (!strength) {
                return bad(name, "the strength is 0 to 1: how far towards the average around each sample");
            }
            ShapeSmooth shapeSmooth{std::move(*terrainShape), float(*strength), 1};
            if (!arguments.rest(2).empty()) {
                const auto radius = numberWithin(arguments.rest(2), 1, 5);
                if (!radius || std::floor(*radius) != *radius) {
                    return bad(name, "the radius is a whole number of samples from 1 to 5");
                }
                shapeSmooth.radius = std::int32_t(*radius);
            }
            return HeightEdit{std::move(shapeSmooth)};
        }
        if (name == "terrain.ramp") {
            if (arguments.size() < 3) {
                return missing(name, "start (x,y or x,y,z), end (x,y or x,y,z) and width");
            }
            const auto startRampEnd = this->parseRampEnd(arguments[0]);
            const auto endRampEnd = this->parseRampEnd(arguments[1]);
            if (!startRampEnd || !endRampEnd) {
                return bad(name, "an end is x,y or x,y,z (world units, the height 0 to 159.375)");
            }
            if (startRampEnd->x == endRampEnd->x && startRampEnd->y == endRampEnd->y) {
                return bad(name, "the ends are at the same point");
            }
            const auto width = numberWithin(arguments.rest(2), 1, 1000);
            if (!width) {
                return bad(name, "the ramp's width is 1 to 1000 world units");
            }
            return HeightEdit{RampTerrain{*startRampEnd, *endRampEnd, float(*width)}};
        }
        if (name == "terrain.heights") {
            if (arguments.size() < 5) {
                return missing(name, "first point (x,y), spacing, columns, rows and the values");
            }
            const auto first = TerrainShapeParser().parseNumbers(arguments[0]);
            if (!first || first->size() != 2) {
                return bad(name, "the first point is x,y (world units)");
            }
            const auto spacing = numberWithin(arguments[1], 1, 10000);
            if (!spacing) {
                return bad(name, "the spacing is 1 to 10000 world units");
            }
            const auto columns = numberWithin(arguments[2], 2, 1024);
            const auto rows = numberWithin(arguments[3], 2, 1024);
            if (!columns || !rows || std::floor(*columns) != *columns || std::floor(*rows) != *rows) {
                return bad(name, "columns and rows are whole numbers from 2 to 1024");
            }
            GridHeights gridHeights{float(first->at(0)),
                                    float(first->at(1)),
                                    float(*spacing),
                                    std::int32_t(*columns),
                                    std::int32_t(*rows),
                                    {}};
            const auto valuesText = arguments.rest(4);
            std::string_view text = valuesText;
            gridHeights.values.reserve(std::size_t(gridHeights.columns) * std::size_t(gridHeights.rows));
            while (!text.empty()) {
                const auto comma = text.find(',');
                const auto value = this->parseHeight(text.substr(0, comma));
                if (!value) {
                    return bad(name, "a value is a height of 0 to 159.375 world units");
                }
                gridHeights.values.push_back(*value);
                text.remove_prefix(comma == std::string_view::npos ? text.size() : comma + 1);
            }
            if (gridHeights.values.size() != std::size_t(gridHeights.columns) * std::size_t(gridHeights.rows)) {
                return bad(name,
                           "the values are columns x rows numbers (" +
                               std::to_string(gridHeights.columns * gridHeights.rows) + "), " +
                               std::to_string(gridHeights.values.size()) + " given");
            }
            return HeightEdit{std::move(gridHeights)};
        }
        return error("error:unknown_command", std::string(name) + ": no such command");
    }
}
