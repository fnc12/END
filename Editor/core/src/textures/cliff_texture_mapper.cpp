#include "textures/cliff_texture_mapper.h"

#include "textures/texture_limits.h"
#include "textures/texture_painter.h"

#include <cmath>
#include <cstdlib>
#include <deque>

namespace end_editor {

    namespace {
        // WorldBuilder's constants (WHeightMapEdit.cpp) with EA's TEXTURE_WIDTH 2048 and TILE_PIXEL_EXTENT 64:
        // the units of the file's cliff infos (this fork's 8192 and 256 give the same ratios).
        constexpr float textureWidth = 2048;
        constexpr std::int32_t tilePixelExtent = 64;
        constexpr float heightScale = 0.625f / 10.0f;  // MAP_HEIGHT_SCALE / MAP_XY_FACTOR
        constexpr float stretchLimit = 1.5f;  // STRETCH_LIMIT: "if it is stretching less than this, don't adjust"
        constexpr float texturePerCell = 32.0f / textureWidth;  // TEX_PER_CELL: 32 texels per cell
        constexpr float minimumUSpan = texturePerCell * 0.4f;  // MIN_U_SPAN

        // A cell of the work lists (WorldBuilder's CProcessNode), with the length of the edge it shares.
        struct ProcessNode {
            std::int32_t x = 0;
            std::int32_t y = 0;
            float length = 0;
        };

        // WorldBuilder's Vector2 with Normalize (1 / sqrt of the squared length).
        struct Direction {
            float x = 0;
            float y = 0;

            void normalize() {
                const float lengthSquared = this->x * this->x + this->y * this->y;
                if (lengthSquared != 0.0f) {
                    const float inverseLength = 1.0f / float(std::sqrt(double(lengthSquared)));
                    this->x *= inverseLength;
                    this->y *= inverseLength;
                }
            }

            void scale(float factor) {
                this->x = float(this->x * factor);
                this->y = float(this->y * factor);
            }

            bool zero() const {
                return this->x == 0 && this->y == 0;
            }
        };

        // The four corners' u: the lowest and the highest of those named.
        void spanOf(float first, float second, float third, float& low, float& high) {
            low = first;
            high = low;
            if (low > second) {
                low = second;
            }
            if (high < second) {
                high = second;
            }
            if (low > third) {
                low = third;
            }
            if (high < third) {
                high = third;
            }
        }

        // Whether any of the four triangles of the corners spans less than MIN_U_SPAN in u.
        bool tooSmall(const CliffCorners& cliffCorners) {
            float low = 0;
            float high = 0;
            spanOf(cliffCorners.u0, cliffCorners.u1, cliffCorners.u3, low, high);
            bool small = high - low < minimumUSpan;
            spanOf(cliffCorners.u1, cliffCorners.u2, cliffCorners.u3, low, high);
            small = small || high - low < minimumUSpan;
            spanOf(cliffCorners.u0, cliffCorners.u1, cliffCorners.u2, low, high);
            small = small || high - low < minimumUSpan;
            spanOf(cliffCorners.u0, cliffCorners.u2, cliffCorners.u3, low, high);
            small = small || high - low < minimumUSpan;
            return small;
        }

        // The lowest and highest u of the four corners.
        void uRange(const CliffCorners& cliffCorners, float& low, float& high) {
            low = cliffCorners.u0;
            high = low;
            for (const float u: {cliffCorners.u1, cliffCorners.u2, cliffCorners.u3}) {
                if (low > u) {
                    low = u;
                }
                if (high < u) {
                    high = u;
                }
            }
        }

        void shiftU(CliffCorners& cliffCorners, float by) {
            cliffCorners.u0 += by;
            cliffCorners.u1 += by;
            cliffCorners.u2 += by;
            cliffCorners.u3 += by;
        }

        // The smaller of the two distances to the minimum height step, made negative when `negative`.
        std::int32_t
        heightNudge(std::int32_t minimumHeightDelta, std::int32_t firstDelta, std::int32_t secondDelta, bool negative) {
            auto delta = std::abs(minimumHeightDelta - std::abs(firstDelta));
            const auto otherDelta = std::abs(minimumHeightDelta - std::abs(secondDelta));
            if (delta > otherDelta) {
                delta = otherDelta;
            }
            return negative ? -delta : delta;
        }
    }

    CliffTextureMapper::CliffTextureMapper(MapTerrain& terrain, TexturePainter& texturePainter) :
        terrain(terrain), texturePainter(texturePainter) {}

    bool CliffTextureMapper::cliffInfosFull() const {
        return this->tooManyCliffInfos;
    }

    std::size_t CliffTextureMapper::cellOf(std::int32_t x, std::int32_t y) const {
        return std::size_t(y) * std::size_t(this->terrain.width) + std::size_t(x);
    }

    CliffCorners CliffTextureMapper::cornersOf(std::int32_t cliffInfo) const {
        const auto& mapCliffInfo = this->terrain.cliffInfos.at(std::size_t(cliffInfo));
        CliffCorners cliffCorners;
        cliffCorners.tile = mapCliffInfo.tile;
        cliffCorners.u0 = mapCliffInfo.uv.at(0);
        cliffCorners.v0 = mapCliffInfo.uv.at(1);
        cliffCorners.u1 = mapCliffInfo.uv.at(2);
        cliffCorners.v1 = mapCliffInfo.uv.at(3);
        cliffCorners.u2 = mapCliffInfo.uv.at(4);
        cliffCorners.v2 = mapCliffInfo.uv.at(5);
        cliffCorners.u3 = mapCliffInfo.uv.at(6);
        cliffCorners.v3 = mapCliffInfo.uv.at(7);
        cliffCorners.flip = mapCliffInfo.flip != 0;
        cliffCorners.mutant = mapCliffInfo.mutant != 0;
        return cliffCorners;
    }

    std::int32_t CliffTextureMapper::addCliffInfo(const CliffCorners& cliffCorners) {
        auto& cliffInfos = this->terrain.cliffInfos;
        if (cliffInfos.empty()) {
            cliffInfos.emplace_back();  // slot 0: a cell's index 0 is "not stretched"
        }
        if (cliffInfos.size() >= std::size_t(numCliffInfo)) {
            this->tooManyCliffInfos = true;
            return 0;  // out of new cliffs
        }
        MapCliffInfo mapCliffInfo;
        mapCliffInfo.tile = cliffCorners.tile;
        mapCliffInfo.uv = {cliffCorners.u0,
                           cliffCorners.v0,
                           cliffCorners.u1,
                           cliffCorners.v1,
                           cliffCorners.u2,
                           cliffCorners.v2,
                           cliffCorners.u3,
                           cliffCorners.v3};
        mapCliffInfo.flip = cliffCorners.flip ? 1 : 0;
        mapCliffInfo.mutant = cliffCorners.mutant ? 1 : 0;
        cliffInfos.push_back(mapCliffInfo);
        return std::int32_t(cliffInfos.size() - 1);
    }

    bool CliffTextureMapper::usMatch(float firstU, float secondU) const {
        if (std::fabs(firstU - secondU) < texturePerCell / 4) {
            return true;
        }
        if (firstU == 0 && secondU > 3 * texturePerCell) {
            return true;
        }
        if (secondU == 0 && firstU > 3 * texturePerCell) {
            return true;
        }
        return false;
    }

    bool CliffTextureMapper::adjust(std::int32_t x, std::int32_t y) {
        auto& terrain = this->terrain;
        const auto currentClass = this->texturePainter.textureClass(x, y, true);
        if (currentClass < 0 || x < 0 || y < 0 || x >= terrain.width - 1 || y >= terrain.height - 1) {
            return false;
        }
        const auto& mapTextureClass = terrain.textureClasses.at(std::size_t(currentClass));
        float textureClassExtent = float(mapTextureClass.width * tilePixelExtent);
        textureClassExtent /= textureWidth;
        const float startU = textureClassExtent / 2;  // centered in the texture
        const float startV = 0;  // the v are moved later
        const auto firstTile = mapTextureClass.firstTile;
        // 0.7 world units in height steps (an Int: 11).
        const auto minimumHeightDelta = std::int32_t(0.7f / heightScale);

        std::vector<std::uint8_t> processed(terrain.heights.size(), 0);
        // WorldBuilder's lists: the cells to do (first in, first out), the mutant cells (last in, first out,
        // taken when the first list runs out) and the flat cells met (done at the end, last in first).
        std::deque<ProcessNode> nodesToProcess{ProcessNode{x, y, 0}};
        std::vector<ProcessNode> mutantNodes;
        std::vector<ProcessNode> flatNodes;
        int nodesProcessed = 0;
        float lowU = 1;
        float lowV = 1;
        float highU = -1;
        float highV = -1;

        while (!nodesToProcess.empty()) {
            const auto currentNode = nodesToProcess.front();
            nodesToProcess.pop_front();
            if (nodesToProcess.empty() && !mutantNodes.empty()) {
                nodesToProcess.push_back(mutantNodes.back());
                mutantNodes.pop_back();
            }
            const auto cell = this->cellOf(currentNode.x, currentNode.y);
            bool classMatch = currentClass == this->texturePainter.textureClass(currentNode.x, currentNode.y, true);
            const auto blend = terrain.blendTileIndexes.at(cell);
            if (blend != 0 && currentClass == this->texturePainter.textureClassOfTile(
                                                  terrain.blendTiles.at(std::size_t(blend)).tile)) {
                classMatch = true;
            }
            if (processed.at(cell) || !classMatch) {
                continue;
            }
            std::int32_t h0 = terrain.heights.at(cell);
            std::int32_t h1 = terrain.heights.at(cell + 1);
            std::int32_t h2 = terrain.heights.at(cell + std::size_t(terrain.width) + 1);
            std::int32_t h3 = terrain.heights.at(cell + std::size_t(terrain.width));
            auto maxH = std::abs(h0 - h1);
            for (const auto deltaH: {std::abs(h1 - h2), std::abs(h2 - h3), std::abs(h3 - h0)}) {
                if (deltaH > maxH) {
                    maxH = deltaH;
                }
            }
            const bool isCliff = float(maxH) * heightScale > stretchLimit / 2.0f;
            const bool flip = std::abs(h2 - h0) >= std::abs(h3 - h1);
            // The corners as heights above corner 0.
            h1 -= h0;
            h2 -= h0;
            h3 -= h0;
            h0 = 0;
            if (!isCliff) {
                flatNodes.push_back(currentNode);  // done in a moment
                continue;
            }

            CliffCorners cliffInfo;
            if (flip) {
                Direction uVector{float(h3 - h0), float(-(h1 - h0))};
                Direction uVector2{float(h2 - h1), float(-(h2 - h3))};
                if (uVector.zero()) {
                    uVector = uVector2;
                }
                if (uVector2.zero()) {
                    uVector2 = uVector;
                }
                if (std::abs(h2 - h1) < minimumHeightDelta && std::abs(h2 - h3) < minimumHeightDelta) {
                    h2 += heightNudge(minimumHeightDelta, h2 - h1, h2 - h3, h2 < h0);
                }
                if (std::abs(h0 - h1) < minimumHeightDelta && std::abs(h0 - h3) < minimumHeightDelta) {
                    h0 += heightNudge(minimumHeightDelta, h0 - h1, h0 - h3, h0 < h2);
                }
                uVector.normalize();
                uVector.scale(texturePerCell);
                uVector2.normalize();
                uVector2.scale(texturePerCell);
                cliffInfo.u0 = startU;
                cliffInfo.v0 = startV - (float(h0) * heightScale * texturePerCell);
                cliffInfo.u1 = startU + uVector.x;
                cliffInfo.v1 = startV - (float(h1) * heightScale * texturePerCell);
                cliffInfo.u2 = startU + uVector.x + uVector2.y;
                cliffInfo.v2 = startV - (float(h2) * heightScale * texturePerCell);
                cliffInfo.u3 = startU + uVector.y;
                cliffInfo.v3 = startV - (float(h3) * heightScale * texturePerCell);
                cliffInfo.flip = true;
            } else {
                Direction uVector{float(h2 - h1), float(-(h1 - h0))};
                Direction uVector2{float(h3 - h0), float(-(h2 - h3))};
                if (uVector.zero()) {
                    uVector = uVector2;
                }
                if (uVector2.zero()) {
                    uVector2 = uVector;
                }
                if (std::abs(h1 - h0) < minimumHeightDelta && std::abs(h1 - h2) < minimumHeightDelta) {
                    h1 += heightNudge(minimumHeightDelta, h1 - h0, h1 - h2, h1 < h3);
                }
                if (std::abs(h3 - h0) < minimumHeightDelta && std::abs(h3 - h2) < minimumHeightDelta) {
                    h3 += heightNudge(minimumHeightDelta, h3 - h0, h3 - h2, h3 < h0);
                }
                uVector.normalize();
                uVector.scale(texturePerCell);
                uVector2.normalize();
                uVector2.scale(texturePerCell);
                cliffInfo.u0 = startU;
                cliffInfo.v0 = startV - (float(h0) * heightScale * texturePerCell);
                cliffInfo.u1 = startU + uVector.x;
                cliffInfo.v1 = startV - (float(h1) * heightScale * texturePerCell);
                cliffInfo.u2 = startU + uVector.x + uVector.y;
                cliffInfo.v2 = startV - (float(h2) * heightScale * texturePerCell);
                cliffInfo.u3 = startU + uVector2.y;
                cliffInfo.v3 = startV - (float(h3) * heightScale * texturePerCell);
                cliffInfo.flip = false;
            }
            cliffInfo.mutant = false;
            cliffInfo.tile = firstTile << 2;

            this->updateForAdjacentCliffs(currentNode.x, currentNode.y, processed, cliffInfo);
            this->adjustForTiling(cliffInfo, textureClassExtent);
            this->texturePainter.setCliffInfoIndex(cell, this->addCliffInfo(cliffInfo));
            processed.at(cell) = 1;
            for (const float u: {cliffInfo.u0, cliffInfo.u1, cliffInfo.u2, cliffInfo.u3}) {
                if (lowU > u) {
                    lowU = u;
                }
                if (highU < u) {
                    highU = u;
                }
            }
            for (const float v: {cliffInfo.v0, cliffInfo.v1, cliffInfo.v2, cliffInfo.v3}) {
                if (lowV > v) {
                    lowV = v;
                }
                if (highV < v) {
                    highV = v;
                }
            }

            // The neighbours sharing a side (west, south, north, east, in WorldBuilder's loop order), each
            // with the length of the shared edge's texture coordinates.
            std::vector<ProcessNode> neighbours;
            for (auto i = currentNode.x - 1; i < currentNode.x + 2; ++i) {
                if (i < 0 || i >= terrain.width - 1) {
                    continue;
                }
                for (auto j = currentNode.y - 1; j < currentNode.y + 2; ++j) {
                    if ((i == currentNode.x && j == currentNode.y) || (i != currentNode.x && j != currentNode.y) ||
                        j < 0 || j >= terrain.height - 1) {
                        continue;
                    }
                    if (processed.at(this->cellOf(i, j))) {
                        continue;
                    }
                    float dx = 0;
                    float dy = 0;
                    if (i < currentNode.x) {
                        dx = cliffInfo.u3 - cliffInfo.u0;  // west
                        dy = cliffInfo.v3 - cliffInfo.v0;
                    } else if (i > currentNode.x) {
                        dx = cliffInfo.u2 - cliffInfo.u1;  // east
                        dy = cliffInfo.v2 - cliffInfo.v1;
                    } else if (j < currentNode.y) {
                        dx = cliffInfo.u1 - cliffInfo.u0;  // south
                        dy = cliffInfo.v1 - cliffInfo.v0;
                    } else {
                        dx = cliffInfo.u2 - cliffInfo.u3;  // north
                        dy = cliffInfo.v2 - cliffInfo.v3;
                    }
                    neighbours.push_back(ProcessNode{i, j, dx * dx + dy * dy});
                }
            }
            // Longest edge first (the first of equal ones); behind a mutant cell they wait.
            while (!neighbours.empty()) {
                std::size_t longest = 0;
                for (std::size_t neighbour = 1; neighbour < neighbours.size(); ++neighbour) {
                    if (neighbours.at(neighbour).length > neighbours.at(longest).length) {
                        longest = neighbour;
                    }
                }
                if (cliffInfo.mutant) {
                    mutantNodes.push_back(neighbours.at(longest));
                } else {
                    nodesToProcess.push_back(neighbours.at(longest));
                }
                neighbours.erase(neighbours.begin() + std::ptrdiff_t(longest));
            }
            ++nodesProcessed;
        }

        while (!flatNodes.empty()) {
            const auto flatNode = flatNodes.back();
            flatNodes.pop_back();
            const auto cell = this->cellOf(flatNode.x, flatNode.y);
            if (!processed.at(cell)) {
                this->texturePainter.setCliffInfoIndex(cell, 0);
                this->updateFlatCell(flatNode.x, flatNode.y, currentClass, processed);
                processed.at(cell) = 1;
            }
        }

        if (nodesProcessed != 0) {
            // The region's v centered on the class's texture.
            const float vDelta = (-textureClassExtent / 2) - (highV + lowV) / 2;
            for (std::size_t cell = 0; cell < processed.size(); ++cell) {
                const auto cliffIndex = terrain.cliffInfoIndexes.at(cell);
                if (!processed.at(cell) || cliffIndex == 0) {
                    continue;
                }
                auto& uv = terrain.cliffInfos.at(std::size_t(cliffIndex)).uv;
                for (const std::size_t v: {1, 3, 5, 7}) {
                    uv.at(v) += vDelta;
                }
            }
        }
        return true;
    }

    bool CliffTextureMapper::adjustForTiling(CliffCorners& cliffInfo, float textureWidth) const {
        float minU = 0;
        float maxU = 0;
        uRange(cliffInfo, minU, maxU);
        const float delta = texturePerCell / 100;

        if (double(maxU - minU) > double(textureWidth) * 0.5) {
            const float middle = (minU + maxU) / 2.0f;
            if (-minU > maxU - textureWidth) {
                // Biased negative, so add.
                for (float* u: {&cliffInfo.u0, &cliffInfo.u1, &cliffInfo.u2, &cliffInfo.u3}) {
                    if (*u < middle) {
                        *u += textureWidth;
                    }
                }
            } else {
                // Biased past the texture's width, so subtract.
                for (float* u: {&cliffInfo.u0, &cliffInfo.u1, &cliffInfo.u2, &cliffInfo.u3}) {
                    if (*u > middle) {
                        *u -= textureWidth;
                    }
                }
            }
            uRange(cliffInfo, minU, maxU);
        }

        if (minU >= textureWidth - delta) {
            shiftU(cliffInfo, -textureWidth);
            minU -= textureWidth;
            maxU -= textureWidth;
        }
        if (maxU < delta) {
            shiftU(cliffInfo, textureWidth);
            minU += textureWidth;
            maxU += textureWidth;
        }

        const auto uBorder = float(double(texturePerCell) * 0.5);
        if (minU >= uBorder && maxU < textureWidth - uBorder) {
            return true;
        }
        if (minU >= -delta && maxU <= textureWidth + delta) {
            for (float* u: {&cliffInfo.u0, &cliffInfo.u1, &cliffInfo.u2, &cliffInfo.u3}) {
                if (*u < uBorder) {
                    *u = 0;
                }
            }
            for (float* u: {&cliffInfo.u0, &cliffInfo.u1, &cliffInfo.u2, &cliffInfo.u3}) {
                if (*u > textureWidth - uBorder) {
                    *u = textureWidth;
                }
            }
            return true;
        }

        if (minU < textureWidth - delta && maxU > textureWidth + delta) {
            shiftU(cliffInfo, -textureWidth);
            minU -= textureWidth;
            maxU -= textureWidth;
        }
        const auto unchanged = cliffInfo;
        float offset = 0;
        // Straddles the 0 line.
        if (maxU > -minU) {
            offset = -minU;
            // Push the lowest up to 0.
            for (float* u: {&cliffInfo.u0, &cliffInfo.u1, &cliffInfo.u2, &cliffInfo.u3}) {
                if (*u < 0) {
                    *u = 0;
                }
            }
        } else {
            // Push the highest down to 0, and offset.
            offset = -maxU;
            for (float* u: {&cliffInfo.u0, &cliffInfo.u1, &cliffInfo.u2, &cliffInfo.u3}) {
                if (*u > 0) {
                    *u = 0;
                }
            }
            shiftU(cliffInfo, textureWidth);
        }
        if (tooSmall(cliffInfo)) {
            cliffInfo.u0 = unchanged.u0 + offset;
            cliffInfo.u1 = unchanged.u1 + offset;
            cliffInfo.u2 = unchanged.u2 + offset;
            cliffInfo.u3 = unchanged.u3 + offset;
            if (maxU < -minU) {
                shiftU(cliffInfo, textureWidth);
            }
            cliffInfo.mutant = true;
        }
        return false;
    }

    void CliffTextureMapper::updateForAdjacentCliffs(std::int32_t x,
                                                     std::int32_t y,
                                                     const std::vector<std::uint8_t>& processed,
                                                     CliffCorners& cliffInfo) const {
        const auto& terrain = this->terrain;
        auto adjusted = cliffInfo;
        for (const bool useMutant: {false, true}) {
            bool lock0 = false;
            bool lock1 = false;
            bool lock2 = false;
            bool lock3 = false;
            for (auto i = x - 1; i < x + 2; ++i) {
                if (i < 0 || i >= terrain.width - 1) {
                    continue;
                }
                for (auto j = y - 1; j < y + 2; ++j) {
                    if ((i == x && j == y) || (i != x && j != y) || j < 0 || j >= terrain.height - 1) {
                        continue;
                    }
                    const auto cell = this->cellOf(i, j);
                    if (!processed.at(cell)) {
                        continue;
                    }
                    const auto cliffIndex = terrain.cliffInfoIndexes.at(cell);
                    if (cliffIndex == 0) {
                        continue;
                    }
                    const auto info = this->cornersOf(cliffIndex);
                    if (info.mutant && !useMutant) {
                        continue;  // don't propagate warped stuff
                    }
                    bool shifted = false;
                    if (i == x) {
                        if (j < y) {
                            // Below.
                            if (lock0 && !this->usMatch(adjusted.u0, info.u3)) {
                                shifted = true;
                            }
                            if (!shifted) {
                                adjusted.u0 = info.u3;
                                adjusted.u1 = info.u2;
                                adjusted.v0 = info.v3;
                                adjusted.v1 = info.v2;
                                lock0 = true;
                                lock1 = true;
                            }
                        } else {
                            // Above.
                            if (lock3 && !this->usMatch(adjusted.u3, info.u0)) {
                                shifted = true;
                            }
                            if (!shifted) {
                                adjusted.u3 = info.u0;
                                adjusted.u2 = info.u1;
                                adjusted.v3 = info.v0;
                                adjusted.v2 = info.v1;
                                lock2 = true;
                                lock3 = true;
                            }
                        }
                    } else if (i < x) {
                        // Left.
                        adjusted.u0 = info.u1;
                        adjusted.u3 = info.u2;
                        adjusted.v0 = info.v1;
                        adjusted.v3 = info.v2;
                        lock0 = true;
                        lock3 = true;
                    } else {
                        // Right.
                        if (lock1 && !this->usMatch(adjusted.u1, info.u0)) {
                            shifted = true;
                        }
                        if (lock2 && !this->usMatch(adjusted.u2, info.u3)) {
                            shifted = true;
                        }
                        if (!shifted) {
                            adjusted.u1 = info.u0;
                            adjusted.u2 = info.u3;
                            adjusted.v1 = info.v0;
                            adjusted.v2 = info.v3;
                            lock2 = true;
                            lock1 = true;
                        }
                    }
                    if (shifted) {
                        adjusted.mutant = true;
                    }
                }
            }
            const int lockCount = int(lock0) + int(lock1) + int(lock2) + int(lock3);
            if (lockCount == 0) {
                continue;
            }
            if (lockCount == 4) {
                cliffInfo = adjusted;
                return;  // all were adjusted
            }
            // The free corners keep their offsets from a locked one (of the cell as worked out alone).
            if (!lock0) {
                if (lock1) {
                    const float deltaU = cliffInfo.u0 - cliffInfo.u1;
                    adjusted.u0 = adjusted.u1 + deltaU;
                    adjusted.v0 = adjusted.v1 + cliffInfo.v0 - cliffInfo.v1;
                } else {
                    const float deltaU = cliffInfo.u0 - cliffInfo.u3;
                    adjusted.u0 = adjusted.u3 + deltaU;
                    adjusted.v0 = adjusted.v3 + cliffInfo.v0 - cliffInfo.v3;
                }
            }
            if (!lock1) {
                if (lock2) {
                    const float deltaU = cliffInfo.u1 - cliffInfo.u2;
                    adjusted.u1 = adjusted.u2 + deltaU;
                    adjusted.v1 = adjusted.v2 + cliffInfo.v1 - cliffInfo.v2;
                }
                if (lock0) {
                    const float deltaU = cliffInfo.u1 - cliffInfo.u0;
                    adjusted.u1 = adjusted.u0 + deltaU;
                    adjusted.v1 = adjusted.v0 + cliffInfo.v1 - cliffInfo.v0;
                }
            }
            if (!lock2) {
                if (lock1) {
                    const float deltaU = cliffInfo.u2 - cliffInfo.u1;
                    adjusted.u2 = adjusted.u1 + deltaU;
                    adjusted.v2 = adjusted.v1 + cliffInfo.v2 - cliffInfo.v1;
                }
                if (lock3) {
                    const float deltaU = cliffInfo.u2 - cliffInfo.u3;
                    adjusted.u2 = adjusted.u3 + deltaU;
                    adjusted.v2 = adjusted.v3 + cliffInfo.v2 - cliffInfo.v3;
                }
            }
            if (!lock3) {
                if (lock2) {
                    const float deltaU = cliffInfo.u3 - cliffInfo.u2;
                    adjusted.u3 = adjusted.u2 + deltaU;
                    adjusted.v3 = adjusted.v2 + cliffInfo.v3 - cliffInfo.v2;
                }
                if (lock0) {
                    const float deltaU = cliffInfo.u3 - cliffInfo.u0;
                    adjusted.u3 = adjusted.u0 + deltaU;
                    adjusted.v3 = adjusted.v0 + cliffInfo.v3 - cliffInfo.v0;
                }
            }

            if (lockCount == 3 && tooSmall(adjusted)) {
                // Take the corner across from the free one and work the others out from it again.
                if (!lock0) {
                    // Leave 2.
                    adjusted.u1 = adjusted.u2 + cliffInfo.u1 - cliffInfo.u2;
                    adjusted.v1 = adjusted.v2 + cliffInfo.v1 - cliffInfo.v2;
                    adjusted.u3 = adjusted.u2 + cliffInfo.u3 - cliffInfo.u2;
                    adjusted.v3 = adjusted.v2 + cliffInfo.v3 - cliffInfo.v2;
                    adjusted.u0 = adjusted.u2 + cliffInfo.u0 - cliffInfo.u2;
                    adjusted.v0 = adjusted.v2 + cliffInfo.v0 - cliffInfo.v2;
                }
                if (!lock1) {
                    // Leave 3.
                    adjusted.u1 = adjusted.u3 + cliffInfo.u1 - cliffInfo.u3;
                    adjusted.v1 = adjusted.v3 + cliffInfo.v1 - cliffInfo.v3;
                    adjusted.u2 = adjusted.u3 + cliffInfo.u2 - cliffInfo.u3;
                    adjusted.v2 = adjusted.v3 + cliffInfo.v2 - cliffInfo.v3;
                    adjusted.u0 = adjusted.u3 + cliffInfo.u0 - cliffInfo.u3;
                    adjusted.v0 = adjusted.v3 + cliffInfo.v0 - cliffInfo.v3;
                }
                if (!lock2) {
                    // Leave 0.
                    adjusted.u1 = adjusted.u0 + cliffInfo.u1 - cliffInfo.u0;
                    adjusted.v1 = adjusted.v0 + cliffInfo.v1 - cliffInfo.v0;
                    adjusted.u3 = adjusted.u0 + cliffInfo.u3 - cliffInfo.u0;
                    adjusted.v3 = adjusted.v0 + cliffInfo.v3 - cliffInfo.v0;
                    adjusted.u2 = adjusted.u0 + cliffInfo.u2 - cliffInfo.u0;
                    adjusted.v2 = adjusted.v0 + cliffInfo.v2 - cliffInfo.v0;
                }
                if (!lock3) {
                    // Leave 1.
                    adjusted.u0 = adjusted.u1 + cliffInfo.u0 - cliffInfo.u1;
                    adjusted.v0 = adjusted.v1 + cliffInfo.v0 - cliffInfo.v1;
                    adjusted.u3 = adjusted.u1 + cliffInfo.u3 - cliffInfo.u1;
                    adjusted.v3 = adjusted.v1 + cliffInfo.v3 - cliffInfo.v1;
                    adjusted.u2 = adjusted.u1 + cliffInfo.u2 - cliffInfo.u1;
                    adjusted.v2 = adjusted.v1 + cliffInfo.v2 - cliffInfo.v1;
                }
                adjusted.mutant = true;
            }

            // "Vertical" edges: an edge of the cell alone that has almost no u span keeps it.
            const float smallU = texturePerCell / 10.0f;
            const auto minimumUDelta = float(double(texturePerCell) * 0.7);
            // The edge (first, second) of almost no u span moved together onto the adjusted middle; the far
            // corners kept at least minimumUDelta away in u, on the side `away` points from (the second far
            // one from `secondFrom`: WorldBuilder takes u1 for it on the west edge, the second itself else).
            const auto straighten = [&](float CliffCorners::* first,
                                        float CliffCorners::* second,
                                        float CliffCorners::* away,
                                        float CliffCorners::* firstFar,
                                        float CliffCorners::* secondFar,
                                        float CliffCorners::* secondFrom) {
                if (std::fabs(cliffInfo.*first - cliffInfo.*second) >= smallU) {
                    return;
                }
                const float cliffAverageU = (cliffInfo.*first + cliffInfo.*second) / 2;
                const float adjustedAverageU = (adjusted.*first + adjusted.*second) / 2;
                adjusted.*first = adjustedAverageU + cliffInfo.*first - cliffAverageU;
                adjusted.*second = adjustedAverageU + cliffInfo.*second - cliffAverageU;
                float deltaU = cliffInfo.*first - cliffInfo.*away;
                if (deltaU == 0) {
                    return;  // WorldBuilder divides by zero here
                }
                deltaU /= std::fabs(deltaU);
                deltaU *= texturePerCell;
                if (std::fabs(adjusted.*first - adjusted.*firstFar) < minimumUDelta) {
                    adjusted.*firstFar = adjusted.*first - deltaU;
                }
                if (std::fabs(adjusted.*second - adjusted.*secondFar) < minimumUDelta) {
                    adjusted.*secondFar = adjusted.*secondFrom - deltaU;
                }
            };
            if (lockCount == 2) {
                if (!lock0 && !lock1) {
                    straighten(&CliffCorners::u0,
                               &CliffCorners::u1,
                               &CliffCorners::u3,
                               &CliffCorners::u3,
                               &CliffCorners::u2,
                               &CliffCorners::u1);
                } else if (!lock1 && !lock2) {
                    straighten(&CliffCorners::u1,
                               &CliffCorners::u2,
                               &CliffCorners::u0,
                               &CliffCorners::u0,
                               &CliffCorners::u3,
                               &CliffCorners::u2);
                } else if (!lock2 && !lock3) {
                    straighten(&CliffCorners::u3,
                               &CliffCorners::u2,
                               &CliffCorners::u0,
                               &CliffCorners::u0,
                               &CliffCorners::u1,
                               &CliffCorners::u2);
                } else if (!lock3 && !lock0) {
                    straighten(&CliffCorners::u0,
                               &CliffCorners::u3,
                               &CliffCorners::u1,
                               &CliffCorners::u1,
                               &CliffCorners::u2,
                               &CliffCorners::u1);
                }
            }
        }
        cliffInfo = adjusted;
    }

    void CliffTextureMapper::updateFlatCell(std::int32_t x,
                                            std::int32_t y,
                                            std::int32_t textureClass,
                                            const std::vector<std::uint8_t>& processed) {
        auto& terrain = this->terrain;
        if (x < 0 || y < 0 || x >= terrain.width || y >= terrain.height || textureClass < 0 ||
            std::size_t(textureClass) >= terrain.textureClasses.size() || terrain.cliffInfoIndexes.empty()) {
            return;
        }
        const bool painting = processed.empty();
        const auto cell = this->cellOf(x, y);
        if (!painting && processed.at(cell)) {
            return;
        }
        if (painting && terrain.cliffInfoIndexes.at(cell) != 0 &&
            textureClass !=
                this->texturePainter.textureClassOfTile(this->cornersOf(terrain.cliffInfoIndexes.at(cell)).tile)) {
            return;  // stretched for another texture
        }
        float textureClassExtent = float(terrain.textureClasses.at(std::size_t(textureClass)).width * tilePixelExtent);
        textureClassExtent /= textureWidth;
        CliffCorners adjusted;
        bool lock0 = false;
        bool lock1 = false;
        bool lock2 = false;
        bool lock3 = false;
        for (auto i = x - 1; i < x + 2; ++i) {
            if (i < 0 || i >= terrain.width - 1) {
                continue;
            }
            for (auto j = y - 1; j < y + 2; ++j) {
                if ((i == x && j == y) || (i != x && j != y) || j < 0 || j >= terrain.height - 1) {
                    continue;
                }
                const auto neighbour = this->cellOf(i, j);
                const auto cliffIndex = terrain.cliffInfoIndexes.at(neighbour);
                if (cliffIndex == 0) {
                    continue;
                }
                const auto info = this->cornersOf(cliffIndex);
                if ((!painting && !processed.at(neighbour)) || info.mutant ||
                    (painting && textureClass != this->texturePainter.textureClassOfTile(info.tile))) {
                    continue;
                }
                bool shifted = false;
                if (i == x) {
                    if (j < y) {
                        // Below.
                        if (lock0 && !this->usMatch(adjusted.u0, info.u3)) {
                            shifted = true;
                        }
                        if (!shifted) {
                            adjusted.u0 = info.u3;
                            adjusted.u1 = info.u2;
                            adjusted.v0 = info.v3;
                            adjusted.v1 = info.v2;
                            lock0 = true;
                            lock1 = true;
                        }
                    } else {
                        // Above.
                        if (lock3 && !this->usMatch(adjusted.u3, info.u0)) {
                            shifted = true;
                        }
                        if (!shifted) {
                            adjusted.u3 = info.u0;
                            adjusted.u2 = info.u1;
                            adjusted.v3 = info.v0;
                            adjusted.v2 = info.v1;
                            lock2 = true;
                            lock3 = true;
                        }
                    }
                } else if (i < x) {
                    // Left.
                    adjusted.u0 = info.u1;
                    adjusted.u3 = info.u2;
                    adjusted.v0 = info.v1;
                    adjusted.v3 = info.v2;
                    lock0 = true;
                    lock3 = true;
                } else {
                    // Right.
                    if (lock1 && !this->usMatch(adjusted.u1, info.u0)) {
                        shifted = true;
                    }
                    if (lock2 && !this->usMatch(adjusted.u2, info.u3)) {
                        shifted = true;
                    }
                    if (!shifted) {
                        adjusted.u1 = info.u0;
                        adjusted.u2 = info.u3;
                        adjusted.v1 = info.v0;
                        adjusted.v2 = info.v3;
                        lock2 = true;
                        lock1 = true;
                    }
                }
            }
        }
        int lockCount = int(lock0) + int(lock1) + int(lock2) + int(lock3);
        if (lockCount < 2) {
            return;  // no adjustment needed
        }
        const auto firstTile = terrain.textureClasses.at(std::size_t(textureClass)).firstTile;
        if (lockCount == 4) {
            float minU = 0;
            float maxU = 0;
            uRange(adjusted, minU, maxU);
            const float delta = texturePerCell / 100;
            if (maxU - minU < delta) {
                // Bad: keep the bigger v.
                adjusted.mutant = true;
                if (adjusted.v3 - adjusted.v0 > adjusted.v2 - adjusted.v0) {
                    lock1 = false;
                    lock2 = false;
                } else {
                    lock3 = false;
                    lock2 = false;
                }
                lockCount = 2;
            }
        }
        if (lockCount == 4) {
            this->adjustForTiling(adjusted, textureClassExtent);
            adjusted.tile = firstTile << 2;
            this->texturePainter.setCliffInfoIndex(cell, this->addCliffInfo(adjusted));
            return;  // all were adjusted
        }

        Direction xVector;
        Direction yVector;
        bool gotXVector = false;
        bool gotYVector = false;
        if (lock0 && lock1) {
            gotXVector = true;
            xVector = Direction{adjusted.u1 - adjusted.u0, adjusted.v1 - adjusted.v0};
        }
        if (lock1 && lock2) {
            gotYVector = true;
            yVector = Direction{adjusted.u2 - adjusted.u1, adjusted.v2 - adjusted.v1};
        }
        if (lock2 && lock3) {
            gotXVector = true;
            xVector = Direction{adjusted.u2 - adjusted.u3, adjusted.v2 - adjusted.v3};
        }
        if (lock3 && lock0) {
            gotYVector = true;
            yVector = Direction{adjusted.u3 - adjusted.u0, adjusted.v3 - adjusted.v0};
        }
        if (!gotXVector && !gotYVector) {
            return;  // two opposite corners: nothing to go by
        }
        if (gotXVector && !gotYVector) {
            yVector.y = -xVector.x;
            yVector.x = xVector.y;
        }
        if (gotYVector && !gotXVector) {
            xVector.y = yVector.x;
            xVector.x = -yVector.y;
        }
        if (!lock0) {
            if (lock1) {
                adjusted.u0 = adjusted.u1 - xVector.x;
                adjusted.v0 = adjusted.v1 - xVector.y;
            } else if (lock3) {
                adjusted.u0 = adjusted.u3 - yVector.x;
                adjusted.v0 = adjusted.v3 - yVector.y;
            }
        }
        if (!lock1) {
            if (lock0) {
                adjusted.u1 = adjusted.u0 + xVector.x;
                adjusted.v1 = adjusted.v0 + xVector.y;
            } else if (lock2) {
                adjusted.u1 = adjusted.u2 - yVector.x;
                adjusted.v1 = adjusted.v2 - yVector.y;
            }
        }
        if (!lock2) {
            if (lock3) {
                adjusted.u2 = adjusted.u3 + xVector.x;
                adjusted.v2 = adjusted.v3 + xVector.y;
            } else if (lock1) {
                adjusted.u2 = adjusted.u1 + yVector.x;
                adjusted.v2 = adjusted.v1 + yVector.y;
            }
        }
        if (!lock3) {
            if (lock2) {
                adjusted.u3 = adjusted.u2 - xVector.x;
                adjusted.v3 = adjusted.v2 - xVector.y;
            } else if (lock0) {
                adjusted.u3 = adjusted.u0 + yVector.x;
                adjusted.v3 = adjusted.v0 + yVector.y;
            }
        }
        adjusted.mutant = false;
        adjusted.tile = firstTile << 2;
        this->adjustForTiling(adjusted, textureClassExtent);
        this->texturePainter.setCliffInfoIndex(cell, this->addCliffInfo(adjusted));
    }
}
