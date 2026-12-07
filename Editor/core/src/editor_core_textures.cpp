// The textures (END-TERRAIN-EDITOR-DESIGN.md, phase T3): the texture names of the commands checked against
// Terrain.ini, the terrain texture of the view made again when the map's texture classes change, and the
// terrain optimized when the map is saved after a texture edit (WorldBuilder's optimizeTiles).

#include "editor_core.h"

#include "terrain_atlas_builder.h"
#include "textures/tile_optimizer.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // The palette's swatch: 64 x 64 pixels.
        constexpr std::uint32_t swatchSize = 64;
    }

    void EditorCore::readTextureSwatch(const std::string& texture, TerrainTextureRow& terrainTextureRow) const {
        end_model::Image image;
        std::string error;
        if (!readGameTexture(this->files, "art/terrain/", texture, image, error) || image.width == 0 ||
            image.height == 0) {
            return;
        }
        std::uint64_t red = 0;
        std::uint64_t green = 0;
        std::uint64_t blue = 0;
        const auto pixels = std::uint64_t(image.width) * image.height;
        for (std::size_t pixel = 0; pixel < image.rgba.size(); pixel += 4) {
            red += image.rgba.at(pixel);
            green += image.rgba.at(pixel + 1);
            blue += image.rgba.at(pixel + 2);
        }
        terrainTextureRow.color = int((red / pixels) << 16 | (green / pixels) << 8 | (blue / pixels));
        // The image halved down to the swatch, then sampled to exactly its size.
        const auto shrunk = shrinkImage(std::move(image), swatchSize);
        terrainTextureRow.thumbnail.resize(std::size_t(swatchSize) * swatchSize * 4);
        for (std::uint32_t y = 0; y < swatchSize; ++y) {
            const auto sourceY = std::min(shrunk.height - 1, y * shrunk.height / swatchSize);
            for (std::uint32_t x = 0; x < swatchSize; ++x) {
                const auto sourceX = std::min(shrunk.width - 1, x * shrunk.width / swatchSize);
                for (std::size_t channel = 0; channel < 4; ++channel) {
                    terrainTextureRow.thumbnail.at((std::size_t(y) * swatchSize + x) * 4 + channel) =
                        char(shrunk.rgba.at((std::size_t(sourceY) * shrunk.width + sourceX) * 4 + channel));
                }
            }
        }
    }

    void EditorCore::runReadTextureSwatches() {
        using namespace sqlite_orm;
        const auto start = std::chrono::steady_clock::now();
        std::size_t done = 0;
        this->storage->transaction([&] {
            while (done < this->pendingSwatches.size() &&
                   (done == 0 || std::chrono::steady_clock::now() - start < this->sliceBudget)) {
                const auto& [id, texture] = this->pendingSwatches.at(done++);
                TerrainTextureRow terrainTextureRow;
                this->readTextureSwatch(texture, terrainTextureRow);
                this->storage->update_all(
                    set(c(&TerrainTextureRow::color) = terrainTextureRow.color,
                        c(&TerrainTextureRow::thumbnail) = std::move(terrainTextureRow.thumbnail)),
                    where(c(&TerrainTextureRow::id) == id));
            }
            this->pendingSwatches.erase(this->pendingSwatches.begin(),
                                        this->pendingSwatches.begin() + std::ptrdiff_t(done));
            if (this->pendingSwatches.empty()) {
                this->textureSwatchRevision = ++this->revision;
                this->storage->update_all(set(c(&StatusRow::textureSwatchRevision) = this->textureSwatchRevision),
                                          where(c(&StatusRow::id) == 1));
            }
            return true;
        });
        if (!this->pendingSwatches.empty()) {
            this->jobs.push_back(ReadTextureSwatches{});
        }
    }

    std::string EditorCore::checkTextures(commands::Edit& edit) {
        auto* textureEdit = std::get_if<TextureEdit>(&edit);
        if (!textureEdit) {
            return "";
        }
        std::string* texture = nullptr;
        if (auto* setTexture = std::get_if<SetTexture>(textureEdit)) {
            texture = &setTexture->texture;
        } else if (auto* paintTexture = std::get_if<PaintTexture>(textureEdit)) {
            texture = &paintTexture->texture;
        } else if (auto* fillTexture = std::get_if<FillTexture>(textureEdit)) {
            texture = &fillTexture->texture;
        }
        if (!texture) {
            return "";
        }
        const auto* type = this->findTerrainType(*texture);
        if (!type) {
            return this->refuse("error:unknown_texture",
                                "No texture class " + *texture + " in Terrain.ini (GET /terrain/textures lists them)");
        }
        *texture = type->name;  // as Terrain.ini writes it: the engine compares the names as written
        return "";
    }

    void EditorCore::rebuildTerrainAtlas() {
        if (!this->document) {
            return;
        }
        using namespace sqlite_orm;
        const auto& terrain = this->document->terrain();
        auto terrainAtlas = TerrainAtlasBuilder().build(terrain, this->files);
        this->storage->update_all(set(c(&MapTextureRow::width) = int(terrainAtlas.atlas.width),
                                      c(&MapTextureRow::height) = int(terrainAtlas.atlas.height),
                                      c(&MapTextureRow::rgba) = std::vector<char>(terrainAtlas.atlas.rgba.begin(),
                                                                                  terrainAtlas.atlas.rgba.end())),
                                  where(c(&MapTextureRow::name) == "terrain"));
        this->tileColors = std::move(terrainAtlas.tileColors);
        this->terrainAtlasLayout = std::move(terrainAtlas.atlasLayout);
        this->atlasTextureClasses = terrain.textureClasses;
        this->storage->update_all(set(c(&MapRow::atlasRevision) = ++this->revision), where(c(&MapRow::id) == 1));
        // Every chunk: the atlas coordinates of every cell moved.
        this->document->takeChangedTerrain();
        this->refreshTerrainView(TerrainRectangle{0, 0, terrain.width, terrain.height});
    }

    std::string EditorCore::savedMapBytes() const {
        if (this->document->texturesEdited()) {
            auto terrain = this->document->terrain();
            if (TileOptimizer().optimize(terrain, this->editor.texturePalette().globalTextureClasses)) {
                return this->document->save(terrain);
            }
        }
        return this->document->save();
    }
}
