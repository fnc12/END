#include "map_preview_maker.h"

#include "end_map/end_map_reader.h"
#include "end_model/image_encoder.h"
#include "end_model/texture.h"
#include "game_files.h"
#include "map_file.h"
#include "map_preview.h"
#include "terrain_atlas_builder.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <variant>

namespace end_editor_tools {

    int MapPreviewMaker::make(const std::vector<std::filesystem::path>& gameFolders,
                              const std::filesystem::path& mapPath,
                              int longSide,
                              const std::filesystem::path& outputPath) const {
        if (longSide <= 0 || longSide > 8192) {
            std::fprintf(stderr, "the long side is from 1 to 8192 pixels\n");
            return 2;
        }
        std::ifstream mapStream(mapPath, std::ios::binary);
        if (!mapStream) {
            std::fprintf(stderr, "cannot read %s\n", mapPath.string().c_str());
            return 1;
        }
        std::string bytes{std::istreambuf_iterator<char>(mapStream), std::istreambuf_iterator<char>()};
        if (mapPath.extension() == ".endmap") {
            auto read = end_map::EndMapReader().read(std::move(bytes));
            if (const auto* readError = std::get_if<end_map::ReadError>(&read)) {
                std::fprintf(stderr, "%s: %s\n", mapPath.string().c_str(), readError->message.c_str());
                return 1;
            }
            const auto& mapChunks = std::get<end_map::MapContent>(read).mapChunks.bytes;
            bytes.assign(mapChunks.begin(), mapChunks.end());
        }
        end_editor::MapFile map;
        std::string error;
        if (!end_editor::parseMap(bytes, map, error)) {
            std::fprintf(stderr, "%s: %s\n", mapPath.string().c_str(), error.c_str());
            return 1;
        }
        end_editor::GameFiles gameFiles;
        std::vector<std::string> warnings;
        if (!gameFiles.mount(gameFolders, warnings, error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        const auto terrainAtlas = end_editor::TerrainAtlasBuilder().build(map.terrain, gameFiles);
        const auto [width, height] = end_editor::mapPreviewShape(map.terrain, longSide);
        const auto southFirst = end_editor::renderMapPreview(map, terrainAtlas.tileColors, width, height);
        // The preview's rows run from the south; an image's from the top (the north).
        end_model::Image image;
        image.width = std::uint32_t(width);
        image.height = std::uint32_t(height);
        image.rgba.resize(southFirst.size());
        const std::size_t rowBytes = std::size_t(width) * 4;
        for (int row = 0; row < height; ++row) {
            std::memcpy(&image.rgba.at(std::size_t(row) * rowBytes),
                        &southFirst.at(std::size_t(height - 1 - row) * rowBytes),
                        rowBytes);
        }
        const std::string png = end_model::ImageEncoder().png(image);
        std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
        if (!output || !output.write(png.data(), std::streamsize(png.size()))) {
            std::fprintf(stderr, "cannot write %s\n", outputPath.string().c_str());
            return 1;
        }
        std::printf("map preview %dx%d (playable %dx%d samples) warnings=%zu\n",
                    width,
                    height,
                    map.terrain.width - 2 * map.terrain.border,
                    map.terrain.height - 2 * map.terrain.border,
                    terrainAtlas.warnings.size());
        for (const auto& warning: terrainAtlas.warnings) {
            std::printf("warning %s\n", warning.c_str());
        }
        return 0;
    }
}
