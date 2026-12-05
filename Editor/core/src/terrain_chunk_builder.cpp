#include "terrain_chunk_builder.h"

#include "map_file.h"
#include "terrain/cliff_rule.h"

#include <algorithm>
#include <cmath>

namespace end_editor {

    namespace {
        constexpr int tilePixels = 64;  // a source tile; a cell shows a 32 x 32 quarter of it
        // Cliff u/v were saved for WorldBuilder's 2048-pixel atlas of 64-pixel tiles.
        constexpr float cliffAtlasPixels = 2048;
    }

    TerrainChunk TerrainChunkBuilder::build(const MapTerrain& terrain,
                                            const TerrainAtlasLayout& atlasLayout,
                                            int x0,
                                            int y0,
                                            int& missingTiles) const {
        const int cellsX = terrain.width - 1;
        const int cellsY = terrain.height - 1;
        TerrainChunk chunk;
        chunk.x = x0;
        chunk.y = y0;
        const auto cells = std::size_t(std::max(std::min(terrainChunkCells, cellsX - x0), 0)) *
                           std::size_t(std::max(std::min(terrainChunkCells, cellsY - y0), 0));
        chunk.vertices.reserve(cells * 4);
        chunk.indices.reserve(cells * 6);
        for (int y = y0; y < std::min(y0 + terrainChunkCells, cellsY); ++y) {
            for (int x = x0; x < std::min(x0 + terrainChunkCells, cellsX); ++x) {
                this->addCell(terrain, atlasLayout, missingTiles, chunk, x, y);
            }
        }
        return chunk;
    }

    int TerrainChunkBuilder::height(const MapTerrain& terrain, int x, int y) const {
        x = std::clamp(x, 0, terrain.width - 1);
        y = std::clamp(y, 0, terrain.height - 1);
        return terrain.heights[std::size_t(y * terrain.width + x)];
    }

    // Atlas corners (cell corner order: (x,y), (x+1,y), (x+1,y+1), (x,y+1)) of the piece of
    // `tile` the cell shows: WorldHeightMap::getUVForTileIndex. Returns true when the
    // corners were stretched for a cliff.
    bool TerrainChunkBuilder::tileCorners(const MapTerrain& terrain,
                                          const TerrainAtlasLayout& atlasLayout,
                                          int& missingTiles,
                                          int cell,
                                          int tile,
                                          float out[4][2]) const {
        const int number = tile >> 2;
        const int c = number >= 0 && std::size_t(number) < atlasLayout.tileClass.size()
                          ? atlasLayout.tileClass[std::size_t(number)]
                          : -1;
        float px[4], py[4];
        bool stretched = false;
        if (c < 0) {
            ++missingTiles;
            const auto& slot = atlasLayout.slots.back();
            px[0] = px[3] = float(slot.x);
            px[1] = px[2] = float(slot.x + 32);
            py[2] = py[3] = float(slot.y);
            py[0] = py[1] = float(slot.y + 32);
        } else {
            const auto& textureClass = terrain.textureClasses[std::size_t(c)];
            const auto& slot = atlasLayout.slots[std::size_t(c)];
            const int width = std::clamp(textureClass.width, 1, 16);
            const int local = number - textureClass.firstTile;
            const int column = local % width, row = (local / width) % width;  // row 0 at the image's bottom
            const float minX = float(slot.x + column * tilePixels + ((tile & 1) ? 32 : 0));
            const float minY = float(slot.y + (width - 1 - row) * tilePixels + ((tile & 2) ? 0 : 32));
            px[0] = px[3] = minX;
            px[1] = px[2] = minX + 32;
            py[2] = py[3] = minY;
            py[0] = py[1] = minY + 32;
            const int cliff = terrain.cliffInfoIndexes.empty() ? 0 : terrain.cliffInfoIndexes[std::size_t(cell)];
            if (cliff > 0) {
                const auto& info = terrain.cliffInfos[std::size_t(cliff)];
                const int infoNumber = info.tile >> 2;
                const int infoClass = infoNumber >= 0 && std::size_t(infoNumber) < atlasLayout.tileClass.size()
                                          ? atlasLayout.tileClass[std::size_t(infoNumber)]
                                          : -1;
                if (infoClass == c) {
                    const float bottom = float(slot.y + width * tilePixels);
                    for (int k = 0; k < 4; ++k) {
                        px[k] = float(slot.x) + info.uv[std::size_t(2 * k)] * cliffAtlasPixels;
                        py[k] = bottom + info.uv[std::size_t(2 * k + 1)] * cliffAtlasPixels;
                    }
                    stretched = info.flip;
                }
            }
        }
        for (int k = 0; k < 4; ++k) {
            out[k][0] = px[k] / float(atlasLayout.atlasWidth);
            out[k][1] = py[k] / float(atlasLayout.atlasHeight);
        }
        return stretched;
    }

    // Per-corner weight of a blend tile and whether the cell's diagonal must turn so the
    // weights interpolate along the blend (WorldHeightMap::getAlphaUVData).
    void TerrainChunkBuilder::blendCorners(const MapBlendTile& blend, float alpha[4], bool& flip) const {
        std::fill_n(alpha, 4, 0.0f);
        flip = false;
        const bool inverted = blend.inverted & 1;
        if (blend.horizontal) {
            flip = blend.inverted & 2;
            if (inverted) {
                alpha[0] = alpha[3] = 1;
            } else {
                alpha[1] = alpha[2] = 1;
            }
        }
        if (blend.vertical) {
            flip = blend.inverted & 2;
            if (inverted) {
                alpha[0] = alpha[1] = 1;
            } else {
                alpha[2] = alpha[3] = 1;
            }
        }
        if (blend.rightDiagonal) {
            if (inverted) {
                alpha[1] = 1;
                if (blend.longDiagonal) {
                    alpha[0] = alpha[2] = 1;
                }
            } else {
                flip = true;
                alpha[2] = 1;
                if (blend.longDiagonal) {
                    alpha[1] = alpha[3] = 1;
                }
            }
        }
        if (blend.leftDiagonal) {
            if (inverted) {
                flip = true;
                alpha[0] = 1;
                if (blend.longDiagonal) {
                    alpha[1] = alpha[3] = 1;
                }
            } else {
                alpha[3] = 1;
                if (blend.longDiagonal) {
                    alpha[0] = alpha[2] = 1;
                }
            }
        }
        if (blend.customEdgeClass >= 0) {  // edge textures are not drawn yet
            std::fill_n(alpha, 4, 0.0f);
            flip = false;
        }
    }

    void TerrainChunkBuilder::addCell(const MapTerrain& terrain,
                                      const TerrainAtlasLayout& atlasLayout,
                                      int& missingTiles,
                                      TerrainChunk& chunk,
                                      int x,
                                      int y) const {
        const int cell = y * terrain.width + x;
        const int cornerX[4] = {x, x + 1, x + 1, x};
        const int cornerY[4] = {y, y, y + 1, y + 1};
        float base[4][2], blend[4][2], extra[4][2];
        float blendAlpha[4] = {}, extraAlpha[4] = {};
        bool flip = false, extraFlip = false;
        bool stretched = false;
        if (terrain.blendTileVersion != 0) {
            stretched = this->tileCorners(terrain,
                                          atlasLayout,
                                          missingTiles,
                                          cell,
                                          terrain.tileIndexes[std::size_t(cell)],
                                          base);
            std::copy_n(&base[0][0], 8, &blend[0][0]);
            std::copy_n(&base[0][0], 8, &extra[0][0]);
            if (const int b = terrain.blendTileIndexes[std::size_t(cell)]; b > 0) {
                const auto& tile = terrain.blendTiles[std::size_t(b)];
                stretched = this->tileCorners(terrain, atlasLayout, missingTiles, cell, tile.tile, blend) || stretched;
                this->blendCorners(tile, blendAlpha, flip);
            }
            if (const int e = terrain.extraBlendTileIndexes[std::size_t(cell)]; e > 0) {
                const auto& tile = terrain.blendTiles[std::size_t(e)];
                this->tileCorners(terrain, atlasLayout, missingTiles, cell, tile.tile, extra);
                this->blendCorners(tile, extraAlpha, extraFlip);
            }
        } else {
            for (int k = 0; k < 4; ++k) {
                base[k][0] = blend[k][0] = extra[k][0] = 0;
                base[k][1] = blend[k][1] = extra[k][1] = 0;
            }
        }
        const int h0 = this->height(terrain, x, y), h1 = this->height(terrain, x + 1, y);
        const int h2 = this->height(terrain, x + 1, y + 1), h3 = this->height(terrain, x, y + 1);
        const bool blended = std::any_of(blendAlpha,
                                         blendAlpha + 4,
                                         [](float a) {
                                             return a > 0;
                                         }) ||
                             std::any_of(extraAlpha, extraAlpha + 4, [](float a) {
                                 return a > 0;
                             });
        if (stretched || !blended) {
            // Cliffs (as the engine does) and plain cells: the diagonal over the smaller height step.
            flip = std::abs(h0 - h2) > std::abs(h1 - h3);
        } else if (!flip) {
            flip = extraFlip;
        }

        const auto first = std::uint32_t(chunk.vertices.size());
        for (int k = 0; k < 4; ++k) {
            const int gx = cornerX[k], gy = cornerY[k];
            TerrainVertex vertex{};
            vertex.position[0] = float(gx - terrain.border) * mapXYFactor;
            vertex.position[1] = float(gy - terrain.border) * mapXYFactor;
            vertex.position[2] = float(this->height(terrain, gx, gy)) * mapHeightScale;
            const float dx =
                float(this->height(terrain, gx + 1, gy) - this->height(terrain, gx - 1, gy)) * mapHeightScale;
            const float dy =
                float(this->height(terrain, gx, gy + 1) - this->height(terrain, gx, gy - 1)) * mapHeightScale;
            const float nx = -dx, ny = -dy, nz = 2 * mapXYFactor;
            const float length = std::sqrt(nx * nx + ny * ny + nz * nz);
            vertex.normal[0] = nx / length;
            vertex.normal[1] = ny / length;
            vertex.normal[2] = nz / length;
            std::copy_n(base[k], 2, vertex.uv);
            std::copy_n(blend[k], 2, vertex.blendUv);
            std::copy_n(extra[k], 2, vertex.extraUv);
            vertex.alpha[0] = blendAlpha[k];
            vertex.alpha[1] = extraAlpha[k];
            chunk.vertices.push_back(vertex);
        }
        // HeightMap.cpp: triangles (0,2,3) (0,1,2); a flipped cell turns the corners by one.
        const std::uint32_t order[2][6] = {{0, 2, 3, 0, 1, 2}, {1, 3, 0, 1, 2, 3}};
        for (const auto index: order[flip ? 1 : 0]) {
            chunk.indices.push_back(first + index);
        }
        if (CliffRule().cliffState(terrain, x, y)) {
            for (const auto index: order[flip ? 1 : 0]) {
                chunk.impassableIndices.push_back(first + index);
            }
        }
    }
}
