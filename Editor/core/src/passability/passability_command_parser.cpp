#include "passability/passability_command_parser.h"

#include "terrain/terrain_shape_parser.h"

namespace end_editor {

    namespace {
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
    }

    std::optional<PassabilityMode> PassabilityCommandParser::modeNamed(std::string_view name, bool automatic) const {
        if (name == "passable") {
            return PassabilityMode::passable;
        }
        if (name == "impassable") {
            return PassabilityMode::impassable;
        }
        if (automatic && name == "auto") {
            return PassabilityMode::fromHeights;
        }
        return std::nullopt;
    }

    bool PassabilityCommandParser::handles(std::string_view name, const commands::CommandArguments& arguments) const {
        if (name == "terrain.tool") {
            return arguments.rest(0) == "passability";
        }
        return name == "terrain.passability_mode" || name == "terrain.passability_overlay" ||
               name == "terrain.passability";
    }

    std::variant<PassabilityEdit, commands::Error>
    PassabilityCommandParser::parse(std::string_view name, const commands::CommandArguments& arguments) const {
        if (name == "terrain.tool") {
            if (arguments.rest(0) != "passability") {
                return bad(name, "the passability tool is passability");
            }
            return PassabilityEdit{UsePassabilityTool{}};
        }
        if (name == "terrain.passability_mode") {
            const auto text = arguments.rest(0);
            if (text.empty()) {
                return missing(name, "the mode (passable or impassable)");
            }
            const auto passabilityMode = this->modeNamed(text, false);
            if (!passabilityMode) {
                return bad(name, "the brush paints passable or impassable");
            }
            return PassabilityEdit{SetPassabilityMode{*passabilityMode}};
        }
        if (name == "terrain.passability_overlay") {
            const auto shown = arguments.rest(0);
            if (shown != "1" && shown != "0") {
                return bad(name, "1 shows the overlay of the passability bits, 0 hides it");
            }
            return PassabilityEdit{ShowPassability{shown == "1"}};
        }
        if (name == "terrain.passability") {
            if (arguments.size() < 2 || arguments[1].empty()) {
                return missing(name, "shape and mode (auto, passable or impassable)");
            }
            auto terrainShape = TerrainShapeParser().parse(arguments[0]);
            if (!terrainShape) {
                return bad(name, shapeHelp);
            }
            const auto passabilityMode = this->modeNamed(arguments.rest(1), true);
            if (!passabilityMode) {
                return bad(name, "the mode is auto (the engine's rule from the heights), passable or impassable");
            }
            return PassabilityEdit{PaintPassability{std::move(*terrainShape), *passabilityMode}};
        }
        return error("error:unknown_command", std::string(name) + ": no such command");
    }
}
