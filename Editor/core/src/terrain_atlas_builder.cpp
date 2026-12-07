#include "terrain_atlas_builder.h"

#include "map_scene.h"
#include "terrain_ini.h"

#include <algorithm>
#include <map>

namespace end_editor {

    namespace {
        constexpr int tilePixels = 64;  // a source tile; a cell shows a 32 x 32 quarter of it
        constexpr int atlasPadding = 4;  // wrapped border around each class, like TerrainTex.cpp
        constexpr int atlasMinWidth = 2048;

        std::string lower(std::string text) {
            for (auto& c: text) {
                if (c >= 'A' && c <= 'Z') {
                    c = char(c - 'A' + 'a');
                }
            }
            return text;
        }

        // Nearest-neighbour resize to a square of `size` pixels (an image of that size is moved
        // through).
        end_model::Image resizeSquare(end_model::Image image, std::uint32_t size) {
            if (image.width == size && image.height == size) {
                return image;
            }
            end_model::Image result;
            result.width = result.height = size;
            result.rgba.resize(std::size_t(size) * size * 4);
            for (std::uint32_t y = 0; y < size; ++y) {
                const auto sy = std::min(image.height - 1, y * image.height / size);
                for (std::uint32_t x = 0; x < size; ++x) {
                    const auto sx = std::min(image.width - 1, x * image.width / size);
                    std::copy_n(&image.rgba[(std::size_t(sy) * image.width + sx) * 4],
                                4,
                                &result.rgba[(std::size_t(y) * size + x) * 4]);
                }
            }
            return result;
        }
    }

    end_model::Image TerrainAtlasBuilder::placeholder(std::uint32_t size) const {
        end_model::Image image;
        image.width = image.height = size;
        image.rgba.resize(std::size_t(size) * size * 4);
        for (std::size_t i = 0; i < image.rgba.size(); i += 4) {
            image.rgba[i] = 128;
            image.rgba[i + 1] = 118;
            image.rgba[i + 2] = 104;
            image.rgba[i + 3] = 255;
        }
        return image;
    }

    TerrainAtlas TerrainAtlasBuilder::build(const MapTerrain& terrain, const GameFiles& files) const {
        TerrainAtlas terrainAtlas;
        // The first Terrain.ini wins; older copies (base Generals under Zero Hour) fill
        // in the names it lacks, which some shipped maps still use.
        std::map<std::string, std::string> types;
        const auto copies = files.readEach("data/ini/terrain.ini", [&](const std::string& text) {
            types.merge(parseTerrainTypes(text));
        });
        if (copies == 0) {
            terrainAtlas.warnings.push_back("Data/INI/Terrain.ini not found");
        }
        std::vector<end_model::Image> images;
        images.reserve(terrain.textureClasses.size() + 1);
        for (const auto& textureClass: terrain.textureClasses) {
            const int size = std::clamp(textureClass.width, 1, 16) * tilePixels;
            end_model::Image image;
            const auto found = types.find(lower(textureClass.name));
            std::string error;
            if (found == types.end()) {
                terrainAtlas.warnings.push_back("terrain " + textureClass.name + " is not in Terrain.ini");
            } else if (!readGameTexture(files, "art/terrain/", found->second, image, error)) {
                terrainAtlas.warnings.push_back("terrain " + textureClass.name + ": " + error);
            }
            if (image.width == 0) {
                image = this->placeholder(std::uint32_t(size));
            }
            images.push_back(resizeSquare(std::move(image), std::uint32_t(size)));
        }
        images.push_back(this->placeholder(tilePixels));  // for tiles of no class

        // Shelf packing, largest first.
        std::vector<std::size_t> order(images.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            order[i] = i;
        }
        std::stable_sort(order.begin(), order.end(), [&](auto a, auto b) {
            return images[a].width > images[b].width;
        });
        int width = atlasMinWidth;
        for (const auto& image: images) {
            width = std::max(width, int(image.width) + 2 * atlasPadding);
        }
        terrainAtlas.atlasLayout.slots.assign(images.size(), TerrainAtlasSlot{});
        int x = 0, y = 0, shelf = 0;
        for (const auto index: order) {
            const int slot = int(images[index].width) + 2 * atlasPadding;
            if (x + slot > width) {
                x = 0;
                y += shelf;
                shelf = 0;
            }
            terrainAtlas.atlasLayout.slots[index] =
                TerrainAtlasSlot{x + atlasPadding, y + atlasPadding, int(images[index].width)};
            x += slot;
            shelf = std::max(shelf, slot);
        }
        const int height = (y + shelf + 3) / 4 * 4;

        auto& atlas = terrainAtlas.atlas;
        atlas.width = std::uint32_t(width);
        atlas.height = std::uint32_t(std::max(height, 4));
        atlas.rgba.assign(std::size_t(atlas.width) * atlas.height * 4, 0);
        terrainAtlas.atlasLayout.atlasWidth = int(atlas.width);
        terrainAtlas.atlasLayout.atlasHeight = int(atlas.height);
        for (std::size_t i = 0; i < images.size(); ++i) {
            const auto& slot = terrainAtlas.atlasLayout.slots[i];
            const auto& image = images[i];
            for (int dy = -atlasPadding; dy < slot.size + atlasPadding; ++dy) {
                const int sy = (dy + slot.size) % slot.size;
                for (int dx = -atlasPadding; dx < slot.size + atlasPadding; ++dx) {
                    const int sx = (dx + slot.size) % slot.size;
                    std::copy_n(&image.rgba[(std::size_t(sy) * image.width + std::size_t(sx)) * 4],
                                4,
                                &atlas.rgba[(std::size_t(slot.y + dy) * atlas.width + std::size_t(slot.x + dx)) * 4]);
                }
            }
        }

        // Tile number -> texture class, and each tile's average color (its 64 px square
        // of the class image, rows from the image's bottom).
        for (std::size_t c = 0; c < terrain.textureClasses.size(); ++c) {
            const auto& textureClass = terrain.textureClasses[c];
            const auto& image = images[c];
            const int width = std::clamp(textureClass.width, 1, 16);
            for (int t = 0; t < textureClass.numTiles && textureClass.firstTile >= 0; ++t) {
                const auto tile = std::size_t(textureClass.firstTile + t);
                auto& tileClass = terrainAtlas.atlasLayout.tileClass;
                if (tile >= tileClass.size()) {
                    tileClass.resize(tile + 1, -1);
                    terrainAtlas.tileColors.resize(tile + 1, {0, 0, 0});
                }
                tileClass[tile] = int(c);
                const int column = t % width, row = (t / width) % width;
                const int x0 = column * tilePixels, y0 = int(image.height) - (row + 1) * tilePixels;
                double sum[3] = {0, 0, 0};
                int count = 0;
                for (int y = std::max(y0, 0); y < std::min(y0 + tilePixels, int(image.height)); ++y) {
                    for (int x = x0; x < std::min(x0 + tilePixels, int(image.width)); ++x) {
                        const auto* pixel = &image.rgba[(std::size_t(y) * image.width + std::size_t(x)) * 4];
                        sum[0] += pixel[0];
                        sum[1] += pixel[1];
                        sum[2] += pixel[2];
                        ++count;
                    }
                }
                if (count > 0) {
                    terrainAtlas.tileColors[tile] = {float(sum[0] / count / 255),
                                                     float(sum[1] / count / 255),
                                                     float(sum[2] / count / 255)};
                }
            }
        }
        return terrainAtlas;
    }
}
