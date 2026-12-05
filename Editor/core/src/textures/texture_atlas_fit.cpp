#include "textures/texture_atlas_fit.h"

#include "textures/texture_limits.h"

#include <array>

namespace end_editor {

    bool TextureAtlasFit::fits(const std::vector<MapTextureClass>& textureClasses) const {
        return this->place(textureClasses).fits;
    }

    TextureAtlasPlacement TextureAtlasFit::place(const std::vector<MapTextureClass>& textureClasses) const {
        TextureAtlasPlacement textureAtlasPlacement;
        constexpr auto tilesPerRow = atlasTilesPerRow;
        std::array<std::array<bool, tilesPerRow>, tilesPerRow> availableGrid{};
        for (auto& row: availableGrid) {
            row.fill(true);
        }
        for (std::int32_t tileWidth = tilesPerRow; tileWidth > 0; --tileWidth) {
            for (const auto& textureClass: textureClasses) {
                const auto width = textureClass.width;
                if (width != tileWidth) {
                    continue;
                }
                bool found = false;
                std::int32_t row = 0;
                std::int32_t column = 0;
                for (row = 0; row < tilesPerRow - width + 1 && !found; ++row) {
                    for (column = 0; column < tilesPerRow - width + 1 && !found; ++column) {
                        if (availableGrid.at(std::size_t(row)).at(std::size_t(column))) {
                            bool open = true;
                            for (std::int32_t i = 0; i < width && open; ++i) {
                                for (std::int32_t j = 0; j < width && open; ++j) {
                                    if (!availableGrid.at(std::size_t(row + j)).at(std::size_t(column + i))) {
                                        open = false;
                                    }
                                }
                            }
                            if (open) {
                                found = true;
                            }
                            break;
                        }
                    }
                    if (found) {
                        break;
                    }
                }
                if (!found) {
                    // The engine gives this class no place and goes on with the next ones.
                    textureAtlasPlacement.fits = false;
                    continue;
                }
                textureAtlasPlacement.placedSlots += width * width;
                for (std::int32_t i = 0; i < width; ++i) {
                    for (std::int32_t j = 0; j < width; ++j) {
                        availableGrid.at(std::size_t(row + j)).at(std::size_t(column + i)) = false;
                    }
                }
            }
        }
        // A width outside 1..tilesPerRow is never placed: the engine leaves such a class without a place.
        for (const auto& textureClass: textureClasses) {
            if (textureClass.width < 1 || textureClass.width > tilesPerRow) {
                textureAtlasPlacement.fits = false;
            }
        }
        return textureAtlasPlacement;
    }
}
