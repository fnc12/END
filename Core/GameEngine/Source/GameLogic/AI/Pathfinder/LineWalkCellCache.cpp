/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// Standalone (no PreRTS.h, no engine objects), so the unit tests build it too (Tests/Catch2/line_walk_cell_cache_tests.cpp).
#include "GameLogic/Pathfinder/LineWalkCellCache.h"

#include <algorithm>

namespace {
    /// A generation must fit in a verdict next to the may-enter bit.
    constexpr UnsignedInt lastGeneration = 0x7FFFFFFFu;
}

void LineWalkCellCache::reset() {
    std::vector<UnsignedInt>().swap(this->verdicts);
    std::vector<UnsignedInt>().swap(this->knownCosts);
    this->extent = {};
    this->height = 0;
    this->key = {};
    this->generation = 0;
}

void LineWalkCellCache::beginSearch(const IRegion2D& extent) {
    const Bool sameExtent = this->extent.lo.x == extent.lo.x && this->extent.lo.y == extent.lo.y &&
                            this->extent.hi.x == extent.hi.x && this->extent.hi.y == extent.hi.y;
    if (!sameExtent || this->verdicts.empty()) {
        this->extent = extent;
        const Int width = extent.hi.x - extent.lo.x + 1;
        const Int height = extent.hi.y - extent.lo.y + 1;
        const size_t cellCount = width > 0 && height > 0 ? static_cast<size_t>(width) * static_cast<size_t>(height) : 0;
        this->verdicts.assign(cellCount, 0);
        this->knownCosts.assign(cellCount, 0);
        this->height = height;
        this->generation = 0;
    }
    this->nextGeneration();
}

void LineWalkCellCache::endSearch() {
    this->nextGeneration();
}

void LineWalkCellCache::useKey(const LineWalkCellKey& key) {
    if (key != this->key) {
        this->key = key;
        this->nextGeneration();
    }
}

void LineWalkCellCache::remember(Int cellX, Int cellY, Bool mayEnter) {
    const Int index = this->cellIndex(cellX, cellY);
    if (index < 0) {
        return;
    }
    this->verdicts.at(static_cast<size_t>(index)) = (this->generation << 1) | (mayEnter ? 1u : 0u);
}

void LineWalkCellCache::rememberCost(Int cellX, Int cellY, UnsignedInt costSoFar) {
    const Int index = this->cellIndex(cellX, cellY);
    if (index < 0 || this->verdicts.at(static_cast<size_t>(index)) != ((this->generation << 1) | 1u)) {
        return;
    }
    this->knownCosts.at(static_cast<size_t>(index)) = (this->getCostTag() << 16) | (costSoFar & 0xFFFFu);
}

void LineWalkCellCache::nextGeneration() {
    ++this->generation;
    if (this->generation > lastGeneration) {
        // The counter went round: an old verdict could carry the new generation.
        std::fill(this->verdicts.begin(), this->verdicts.end(), 0);
        this->generation = 1;
    }
    if (this->getCostTag() == 0) {
        // The cost tag went round: an old cost could carry the new tag. Tag 0 is never used.
        std::fill(this->knownCosts.begin(), this->knownCosts.end(), 0);
        ++this->generation;
    }
}
