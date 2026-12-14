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

// Standalone (no PreRTS.h): the unit tests build it too (Tests/Catch2/open_list_cost_index_tests.cpp).
#include "GameLogic/Pathfinder/OpenListCostIndex.h"

#include <algorithm>

void OpenListCostIndex::enable() {
    this->enabled = true;
    this->buckets.assign(costCount, OpenListCostBucket{});
    this->usedCostWords.assign(wordCount, 0);
    this->clear();
}

Bool OpenListCostIndex::isUsable() const {
    return this->usable;
}

void OpenListCostIndex::clear() {
    if (!this->enabled) {
        return;
    }
    if (this->cellCount != 0 || !this->usable) {
        // Cells left by a released list or a list that was walked: forget them all.
        for (UnsignedInt summaryIndex = 0; summaryIndex < summaryWordCount; ++summaryIndex) {
            std::uint64_t summary = this->usedWordSummary.at(summaryIndex);
            while (summary != 0) {
                const Int bit = this->highestBit(summary);
                summary &= ~(std::uint64_t{1} << bit);
                const UnsignedInt wordIndex = summaryIndex * 64 + static_cast<UnsignedInt>(bit);
                std::uint64_t word = this->usedCostWords.at(wordIndex);
                while (word != 0) {
                    const Int costBit = this->highestBit(word);
                    word &= ~(std::uint64_t{1} << costBit);
                    this->buckets.at(wordIndex * 64 + static_cast<UnsignedInt>(costBit)) = OpenListCostBucket{};
                }
                this->usedCostWords.at(wordIndex) = 0;
            }
        }
        this->usedWordSummary.fill(0);
        this->cellCount = 0;
    }
    this->usable = true;
}

void OpenListCostIndex::stopUsing() {
    this->usable = false;
}

UnsignedInt OpenListCostIndex::getCellCount() const {
    return this->cellCount;
}

PathfindCell* OpenListCostIndex::findLastCellNotAbove(UnsignedInt totalCost) const {
    const Int cost = this->findHighestUsedCostNotAbove(totalCost);
    if (cost < 0) {
        return nullptr;
    }
    return this->buckets.at(static_cast<UnsignedInt>(cost)).lastCell;
}

void OpenListCostIndex::add(PathfindCell& cell, UnsignedInt totalCost) {
    OpenListCostBucket& bucket = this->buckets.at(totalCost);
    if (bucket.cellCount == 0) {
        bucket.firstCell = &cell;
        const UnsignedInt wordIndex = totalCost / 64;
        this->usedCostWords.at(wordIndex) |= std::uint64_t{1} << (totalCost % 64);
        this->usedWordSummary.at(wordIndex / 64) |= std::uint64_t{1} << (wordIndex % 64);
    }
    bucket.lastCell = &cell;
    ++bucket.cellCount;
    ++this->cellCount;
}

void OpenListCostIndex::remove(PathfindCell& cell,
                               UnsignedInt totalCost,
                               PathfindCell* previousCell,
                               PathfindCell* nextCell) {
    OpenListCostBucket& bucket = this->buckets.at(totalCost);
    if (bucket.cellCount == 0) {
        // Not a cell the index knows: it can no longer answer for this list.
        this->stopUsing();
        return;
    }
    --bucket.cellCount;
    --this->cellCount;
    if (bucket.cellCount == 0) {
        bucket = OpenListCostBucket{};
        const UnsignedInt wordIndex = totalCost / 64;
        std::uint64_t& word = this->usedCostWords.at(wordIndex);
        word &= ~(std::uint64_t{1} << (totalCost % 64));
        if (word == 0) {
            this->usedWordSummary.at(wordIndex / 64) &= ~(std::uint64_t{1} << (wordIndex % 64));
        }
        return;
    }
    // The list is in cost order: the cells of one cost are next to each other.
    if (bucket.firstCell == &cell) {
        bucket.firstCell = nextCell;
    }
    if (bucket.lastCell == &cell) {
        bucket.lastCell = previousCell;
    }
}

Int OpenListCostIndex::findHighestUsedCostNotAbove(UnsignedInt totalCost) const {
    if (totalCost >= costCount) {
        totalCost = costCount - 1;
    }
    const UnsignedInt wordIndex = totalCost / 64;
    const UnsignedInt bitInWord = totalCost % 64;
    const std::uint64_t wordMask = bitInWord == 63 ? ~std::uint64_t{0} : ((std::uint64_t{1} << (bitInWord + 1)) - 1);
    const std::uint64_t word = this->usedCostWords.at(wordIndex) & wordMask;
    if (word != 0) {
        return static_cast<Int>(wordIndex * 64) + this->highestBit(word);
    }
    // A lower word with costs: first in this summary word, then in the lower summary words.
    Int summaryIndex = static_cast<Int>(wordIndex / 64);
    const UnsignedInt bitInSummary = wordIndex % 64;
    std::uint64_t summary =
        this->usedWordSummary.at(static_cast<UnsignedInt>(summaryIndex)) & ((std::uint64_t{1} << bitInSummary) - 1);
    while (summary == 0) {
        --summaryIndex;
        if (summaryIndex < 0) {
            return -1;
        }
        summary = this->usedWordSummary.at(static_cast<UnsignedInt>(summaryIndex));
    }
    const UnsignedInt lowerWordIndex =
        static_cast<UnsignedInt>(summaryIndex) * 64 + static_cast<UnsignedInt>(this->highestBit(summary));
    return static_cast<Int>(lowerWordIndex * 64) + this->highestBit(this->usedCostWords.at(lowerWordIndex));
}

Int OpenListCostIndex::highestBit(std::uint64_t value) const {
    Int bit = 0;
    if (value >> 32) {
        value >>= 32;
        bit += 32;
    }
    if (value >> 16) {
        value >>= 16;
        bit += 16;
    }
    if (value >> 8) {
        value >>= 8;
        bit += 8;
    }
    if (value >> 4) {
        value >>= 4;
        bit += 4;
    }
    if (value >> 2) {
        value >>= 2;
        bit += 2;
    }
    if (value >> 1) {
        bit += 1;
    }
    return bit;
}
