#include "new_map/new_map_command_parser.h"

#include "map_file.h"
#include "new_map/new_map_size.h"

#include <charconv>

namespace end_editor {

    namespace {
        // The highest ground of a height map: 255 steps of MAP_HEIGHT_SCALE (WHM.h K_MAX_HEIGHT).
        constexpr float highestHeight = 255 * mapHeightScale;
        constexpr int maximumStartPositions = 8;  // MAX_SLOTS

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

    bool NewMapCommandParser::handles(std::string_view name) const {
        return name == "map.new" || name == "map.start" || name == "map.starts";
    }

    std::optional<std::int32_t> NewMapCommandParser::parseWhole(std::string_view text) const {
        std::int32_t value = 0;
        const auto end = text.data() + text.size();
        const auto [last, errorCode] = std::from_chars(text.data(), end, value);
        if (text.empty() || errorCode != std::errc() || last != end) {
            return std::nullopt;
        }
        return value;
    }

    std::variant<NewMap, commands::Error>
    NewMapCommandParser::parseNewMap(const commands::CommandArguments& arguments) const {
        constexpr std::string_view name = "map.new";
        if (arguments.size() < 7) {
            return missing(name,
                           "name, width, height, border (cells), base height (world units), texture (a Terrain.ini "
                           "type) and start positions (2 to 8)");
        }
        NewMap newMap;
        newMap.name = std::string(arguments[0]);
        if (newMap.name.find_first_not_of(" .") == std::string::npos) {
            return missing(name, "name: type a name for the map");
        }
        if (newMap.name.find_first_of("/\\:") != std::string::npos) {
            return bad(name, "a map name cannot have / \\ or : in it");
        }
        const auto width = this->parseWhole(arguments[1]);
        const auto height = this->parseWhole(arguments[2]);
        const auto border = this->parseWhole(arguments[3]);
        if (!width || !height || !border || *width < 1 || *height < 1 || *border < 0) {
            return bad(name, "the width and height are whole numbers of cells (1 or more), the border 0 or more");
        }
        const NewMapSize newMapSize;
        if (!newMapSize.engineAllows(*width, *height, *border)) {
            return bad(name,
                       "the game takes at most 8192 samples per side and 4096 x 4096 in all, the width and height "
                       "with the border on both sides");
        }
        if (!newMapSize.fits(*width, *height, *border)) {
            return bad(name,
                       "too big for the game to send to the other players (an .endmap is sent up to 16 MB): with a "
                       "border of " +
                           std::to_string(*border) + " a square map is at most " +
                           std::to_string(newMapSize.largestSquare(*border)) + " cells per side");
        }
        newMap.width = *width;
        newMap.height = *height;
        newMap.border = *border;
        const auto baseHeight = commands::parseNumber(arguments[4]);
        if (!baseHeight || *baseHeight < 0 || *baseHeight > double(highestHeight)) {
            return bad(name, "the base height is a number of world units from 0 to 159.375");
        }
        newMap.baseHeight = float(*baseHeight);
        newMap.texture = std::string(arguments[5]);
        if (newMap.texture.empty()) {
            return missing(name, "texture (a Terrain.ini type, GET /terrain/textures lists them)");
        }
        const auto startPositions = this->parseWhole(arguments[6]);
        if (!startPositions || *startPositions < 2 || *startPositions > maximumStartPositions) {
            return bad(name,
                       "a new map has 2 to 8 start positions (a map of fewer is not in the game's skirmish and "
                       "multiplayer lists)");
        }
        newMap.startPositions = *startPositions;
        if (!arguments[7].empty() && arguments[7] != "replace") {
            return bad(name, "the last argument is \"replace\" or nothing");
        }
        newMap.replace = arguments[7] == "replace";
        return newMap;
    }

    std::variant<StartPositionEdit, commands::Error>
    NewMapCommandParser::parseStartPositionEdit(std::string_view name,
                                                const commands::CommandArguments& arguments) const {
        if (name == "map.starts") {
            const auto count = this->parseWhole(arguments[0]);
            if (!count || *count < 0 || *count > maximumStartPositions) {
                return bad(name, "the number of start positions is 0 to 8");
            }
            return StartPositionEdit{SetStartPositionCount{*count}};
        }
        if (arguments.size() < 2) {
            return missing(name, "start position (1 to 8) and point (x,y in world units)");
        }
        const auto start = this->parseWhole(arguments[0]);
        if (!start || *start < 1 || *start > maximumStartPositions) {
            return bad(name, "a start position is 1 to 8 (the waypoint Player_<n>_Start)");
        }
        const auto point = arguments[1];
        const auto comma = point.find(',');
        const auto x = comma == std::string_view::npos ? std::nullopt : commands::parseNumber(point.substr(0, comma));
        const auto y = comma == std::string_view::npos ? std::nullopt : commands::parseNumber(point.substr(comma + 1));
        if (!x || !y) {
            return bad(name, "the point is x,y (world units)");
        }
        return StartPositionEdit{SetStartPosition{*start, PolygonPoint{float(*x), float(*y)}}};
    }
}
