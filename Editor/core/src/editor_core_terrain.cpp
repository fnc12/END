// The view's side of terrain edits (END-TERRAIN-EDITOR-DESIGN.md 5, "Dirty chunks only"): after an edit,
// undo or redo changed the ground, only the terrain chunks over it are built again.

#include "editor_core.h"

#include "terrain_chunk_builder.h"

#include <algorithm>
#include <cstring>

namespace end_editor {

    void EditorCore::refreshTerrainView(const TerrainRectangle& terrainRectangle) {
        if (!this->document) {
            return;
        }
        using namespace sqlite_orm;
        const auto& terrain = this->document->terrain();
        const std::int64_t terrainRevision = ++this->revision;
        // A changed sample moves the corners of the cells around it and the normals of the samples next to
        // it (TerrainChunkBuilder: a normal is from the samples on either side), so two more on each side.
        const auto cellsX = terrain.width - 1;
        const auto cellsY = terrain.height - 1;
        const auto x0 = std::max(terrainRectangle.x0 - 2, 0);
        const auto y0 = std::max(terrainRectangle.y0 - 2, 0);
        const auto x1 = std::min(terrainRectangle.x1 + 2, cellsX);
        const auto y1 = std::min(terrainRectangle.y1 + 2, cellsY);
        const TerrainChunkBuilder terrainChunkBuilder;
        int missingTiles = 0;
        for (auto chunkY = y0 / terrainChunkCells * terrainChunkCells; chunkY < y1; chunkY += terrainChunkCells) {
            for (auto chunkX = x0 / terrainChunkCells * terrainChunkCells; chunkX < x1; chunkX += terrainChunkCells) {
                const auto terrainChunk =
                    terrainChunkBuilder.build(terrain, this->terrainAtlasLayout, chunkX, chunkY, missingTiles);
                std::vector<char> vertices(terrainChunk.vertices.size() * sizeof(TerrainVertex));
                if (!vertices.empty()) {
                    std::memcpy(vertices.data(), terrainChunk.vertices.data(), vertices.size());
                }
                std::vector<char> indices(terrainChunk.indices.size() * sizeof(std::uint32_t));
                if (!indices.empty()) {
                    std::memcpy(indices.data(), terrainChunk.indices.data(), indices.size());
                }
                std::vector<char> impassableIndices(terrainChunk.impassableIndices.size() * sizeof(std::uint32_t));
                if (!impassableIndices.empty()) {
                    std::memcpy(impassableIndices.data(),
                                terrainChunk.impassableIndices.data(),
                                impassableIndices.size());
                }
                this->storage->update_all(set(c(&MapTerrainRow::vertices) = std::move(vertices),
                                              c(&MapTerrainRow::indices) = std::move(indices),
                                              c(&MapTerrainRow::impassableIndices) = std::move(impassableIndices),
                                              c(&MapTerrainRow::revision) = terrainRevision),
                                          where(c(&MapTerrainRow::x) == chunkX and c(&MapTerrainRow::y) == chunkY));
            }
        }
        const auto& heights = terrain.heights;
        this->storage->update_all(set(c(&MapRow::heights) = std::vector<char>(heights.begin(), heights.end()),
                                      c(&MapRow::terrainRevision) = terrainRevision),
                                  where(c(&MapRow::id) == 1));
        // The objects on that ground: their height above it stays, so where they are drawn moves.
        const auto worldX0 = float(terrainRectangle.x0 - 1 - terrain.border) * mapXYFactor;
        const auto worldY0 = float(terrainRectangle.y0 - 1 - terrain.border) * mapXYFactor;
        const auto worldX1 = float(terrainRectangle.x1 + 1 - terrain.border) * mapXYFactor;
        const auto worldY1 = float(terrainRectangle.y1 + 1 - terrain.border) * mapXYFactor;
        bool objectsMoved = false;
        for (const auto& entry: this->document->objects()) {
            if (entry.id == 0 || entry.removed || entry.object.x < worldX0 || entry.object.x > worldX1 ||
                entry.object.y < worldY0 || entry.object.y > worldY1) {
                continue;
            }
            this->writeMapObject(entry.id);
            objectsMoved = true;
        }
        if (objectsMoved) {
            this->storage->update_all(set(c(&MapRow::objectRevision) = ++this->revision), where(c(&MapRow::id) == 1));
        }
    }
}
