#include "textures/texture_command_parser.h"

#include "terrain/terrain_shape_parser.h"

#include <cmath>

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

    std::optional<TextureTool> TextureCommandParser::textureToolNamed(std::string_view name) const {
        if (name == "paint") {
            return TextureTool::paint;
        }
        if (name == "fill") {
            return TextureTool::fill;
        }
        if (name == "eyedropper") {
            return TextureTool::eyedropper;
        }
        if (name == "blend") {
            return TextureTool::blend;
        }
        if (name == "cliff_texture") {
            return TextureTool::cliffTexture;
        }
        return std::nullopt;
    }

    std::optional<std::array<float, 2>> TextureCommandParser::parsePoint(std::string_view text) const {
        const auto numbers = TerrainShapeParser().parseNumbers(text);
        if (!numbers || numbers->size() != 2) {
            return std::nullopt;
        }
        return std::array<float, 2>{float(numbers->at(0)), float(numbers->at(1))};
    }

    bool TextureCommandParser::handles(std::string_view name, const commands::CommandArguments& arguments) const {
        if (name == "terrain.tool") {
            return this->textureToolNamed(arguments.rest(0)).has_value();
        }
        return name == "terrain.texture" || name == "terrain.paint" || name == "terrain.fill" ||
               name == "terrain.blend" || name == "terrain.cliff_texture";
    }

    std::variant<TextureEdit, commands::Error>
    TextureCommandParser::parse(std::string_view name, const commands::CommandArguments& arguments) const {
        if (name == "terrain.tool") {
            const auto textureTool = this->textureToolNamed(arguments.rest(0));
            if (!textureTool) {
                return bad(name, "the texture tools are paint, fill, eyedropper, blend and cliff_texture");
            }
            return TextureEdit{UseTextureTool{*textureTool}};
        }
        if (name == "terrain.texture") {
            const auto texture = arguments.rest(0);
            if (texture.empty()) {
                return missing(name, "the texture class (a Terrain.ini name, GET /terrain/textures lists them)");
            }
            return TextureEdit{SetTexture{texture}};
        }
        if (name == "terrain.paint") {
            if (arguments.size() < 2 || arguments[1].empty()) {
                return missing(name, "shape and texture class");
            }
            auto terrainShape = TerrainShapeParser().parse(arguments[0]);
            if (!terrainShape) {
                return bad(name, shapeHelp);
            }
            PaintTexture paintTexture;
            paintTexture.terrainShape = std::move(*terrainShape);
            paintTexture.texture = std::string(arguments[1]);
            const auto blend = arguments.rest(2);
            if (blend == "none") {
                paintTexture.autoBlend = false;
            } else if (!blend.empty() && blend != "auto") {
                return bad(name, "the blend is auto (the edges blended outward, the default) or none");
            }
            return TextureEdit{std::move(paintTexture)};
        }
        if (name == "terrain.fill") {
            if (arguments.size() < 2 || arguments[1].empty()) {
                return missing(name, "point (x,y) and texture class");
            }
            const auto point = this->parsePoint(arguments[0]);
            if (!point) {
                return bad(name, "the point is x,y (world units)");
            }
            FillTexture fillTexture{point->at(0), point->at(1), std::string(arguments[1]), false};
            const auto mode = arguments.rest(2);
            if (mode == "replace") {
                fillTexture.replace = true;
            } else if (!mode.empty()) {
                return bad(name, "the last argument is replace (every cell of that texture on the map) or none");
            }
            return TextureEdit{std::move(fillTexture)};
        }
        if (name == "terrain.blend") {
            const auto point = this->parsePoint(arguments.rest(0));
            if (!point) {
                return bad(name, "the point is x,y (world units)");
            }
            return TextureEdit{BlendTextureEdges{point->at(0), point->at(1)}};
        }
        if (name == "terrain.cliff_texture") {
            const auto point = this->parsePoint(arguments.rest(0));
            if (!point) {
                return bad(name, "the point is x,y (world units)");
            }
            return TextureEdit{AdjustCliffTexture{point->at(0), point->at(1)}};
        }
        return error("error:unknown_command", std::string(name) + ": no such command");
    }
}
