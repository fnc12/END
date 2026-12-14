// GeneralsX @performance fnc12 14/12/2026 Where a cell goes in the pathfinder's open list
// (Core/GameEngine/Include/GameLogic/Pathfinder/OpenListCostIndex.h). Retail's insertion sort puts a new cell right after
// the last listed cell whose total cost is not above its own; the index must name exactly that cell, or paths change and
// games desync. The list here is a plain vector kept in the walk's order; the cells are only addresses to the index.
#include <catch2/catch_all.hpp>

#include "GameLogic/Pathfinder/OpenListCostIndex.h"

#include <array>
#include <cstdint>
#include <vector>

namespace {
    /// A pathfind cell stands in as an address: the index never looks inside one.
    class FakeCells {
      public:
        PathfindCell* cell(size_t number) {
            return reinterpret_cast<PathfindCell*>(&this->storage.at(number));
        }

      private:
        std::array<std::uint64_t, 4096> storage = {};
    };

    /// One listed cell of the reference list.
    struct ListedCell {
        PathfindCell* cell = nullptr;

        UnsignedInt totalCost = 0;
    };

    /// The open list as retail's walk keeps it: a new cell after every cell whose cost is not above its own.
    class ReferenceList {
      public:
        /// The cell the walk inserts after (null: at the head).
        PathfindCell* lastCellNotAbove(UnsignedInt totalCost) const {
            PathfindCell* last = nullptr;
            for (const ListedCell& listedCell: this->cells) {
                if (listedCell.totalCost > totalCost) {
                    break;
                }
                last = listedCell.cell;
            }
            return last;
        }

        void insert(PathfindCell* cell, UnsignedInt totalCost) {
            size_t position = 0;
            while (position < this->cells.size() && this->cells.at(position).totalCost <= totalCost) {
                ++position;
            }
            this->cells.insert(this->cells.begin() + static_cast<std::ptrdiff_t>(position),
                               ListedCell{cell, totalCost});
        }

        /// Takes the cell at this position off; its cost and neighbours (null at an end).
        ListedCell removeAt(size_t position, PathfindCell*& previousCell, PathfindCell*& nextCell) {
            const ListedCell removed = this->cells.at(position);
            previousCell = position > 0 ? this->cells.at(position - 1).cell : nullptr;
            nextCell = position + 1 < this->cells.size() ? this->cells.at(position + 1).cell : nullptr;
            this->cells.erase(this->cells.begin() + static_cast<std::ptrdiff_t>(position));
            return removed;
        }

        size_t size() const {
            return this->cells.size();
        }

      private:
        std::vector<ListedCell> cells;
    };

    /// The same numbers on every platform.
    class NumberSource {
      public:
        UnsignedInt next(UnsignedInt bound) {
            this->state = this->state * 1664525u + 1013904223u;
            return (this->state >> 8) % bound;
        }

      private:
        UnsignedInt state = 12345u;
    };
}

TEST_CASE("An empty open list puts the first cell at the head", "[pathfinder][open-list]") {
    OpenListCostIndex index;
    index.enable();
    REQUIRE(index.isUsable());
    REQUIRE(index.getCellCount() == 0);
    REQUIRE(index.findLastCellNotAbove(0) == nullptr);
    REQUIRE(index.findLastCellNotAbove(65535) == nullptr);
}

TEST_CASE("A new cell goes after the last cell of the highest cost not above its own", "[pathfinder][open-list]") {
    FakeCells cells;
    OpenListCostIndex index;
    index.enable();
    index.add(*cells.cell(0), 100);
    index.add(*cells.cell(1), 100);
    index.add(*cells.cell(2), 300);

    REQUIRE(index.findLastCellNotAbove(99) == nullptr);
    REQUIRE(index.findLastCellNotAbove(100) == cells.cell(1));  // equal costs keep their order: after the last one
    REQUIRE(index.findLastCellNotAbove(299) == cells.cell(1));
    REQUIRE(index.findLastCellNotAbove(300) == cells.cell(2));
    REQUIRE(index.findLastCellNotAbove(65535) == cells.cell(2));
    REQUIRE(index.getCellCount() == 3);
}

TEST_CASE("Taking cells off keeps the first and last cell of each cost", "[pathfinder][open-list]") {
    FakeCells cells;
    OpenListCostIndex index;
    index.enable();
    index.add(*cells.cell(0), 50);
    index.add(*cells.cell(1), 50);
    index.add(*cells.cell(2), 50);
    index.add(*cells.cell(3), 70);

    index.remove(*cells.cell(2), 50, cells.cell(1), cells.cell(3));  // the last of cost 50
    REQUIRE(index.findLastCellNotAbove(60) == cells.cell(1));
    index.remove(*cells.cell(0), 50, nullptr, cells.cell(1));  // the head
    REQUIRE(index.findLastCellNotAbove(60) == cells.cell(1));
    index.remove(*cells.cell(1), 50, nullptr, cells.cell(3));  // the last of its cost
    REQUIRE(index.findLastCellNotAbove(60) == nullptr);
    REQUIRE(index.findLastCellNotAbove(70) == cells.cell(3));
    REQUIRE(index.getCellCount() == 1);
}

TEST_CASE("The index names the walk's place through thousands of inserts and removals", "[pathfinder][open-list]") {
    FakeCells cells;
    OpenListCostIndex index;
    index.enable();
    ReferenceList reference;
    NumberSource numbers;
    std::vector<size_t> freeCells;
    for (size_t number = 0; number < 4096; ++number) {
        freeCells.push_back(4095 - number);
    }
    for (int round = 0; round < 20000; ++round) {
        const Bool insert = reference.size() == 0 || (freeCells.size() > 0 && numbers.next(3) != 0);
        if (insert) {
            // Costs bunch together (as in a search) and sometimes sit at the ends of the range.
            UnsignedInt totalCost = 1000 + numbers.next(200);
            if (numbers.next(50) == 0) {
                totalCost = numbers.next(2) == 0 ? 0 : 65535;
            }
            PathfindCell* cell = cells.cell(freeCells.back());
            freeCells.pop_back();
            REQUIRE(index.findLastCellNotAbove(totalCost) == reference.lastCellNotAbove(totalCost));
            reference.insert(cell, totalCost);
            index.add(*cell, totalCost);
        } else {
            // Mostly the head (the search takes the cheapest), sometimes any cell (a cost got lower).
            const size_t position = numbers.next(4) == 0 ? numbers.next(static_cast<UnsignedInt>(reference.size())) : 0;
            PathfindCell* previousCell = nullptr;
            PathfindCell* nextCell = nullptr;
            const ListedCell removed = reference.removeAt(position, previousCell, nextCell);
            index.remove(*removed.cell, removed.totalCost, previousCell, nextCell);
            freeCells.push_back(static_cast<size_t>(reinterpret_cast<std::uint64_t*>(removed.cell) -
                                                    reinterpret_cast<std::uint64_t*>(cells.cell(0))));
        }
        REQUIRE(index.getCellCount() == reference.size());
        REQUIRE(index.isUsable());
    }
}

TEST_CASE("An index that missed a change is not used until the list is cleared", "[pathfinder][open-list]") {
    FakeCells cells;
    OpenListCostIndex index;
    index.enable();
    index.add(*cells.cell(0), 10);
    index.remove(*cells.cell(1), 20, nullptr, nullptr);  // a cell it never got
    REQUIRE_FALSE(index.isUsable());

    index.clear();
    REQUIRE(index.isUsable());
    REQUIRE(index.getCellCount() == 0);
    REQUIRE(index.findLastCellNotAbove(65535) == nullptr);

    index.add(*cells.cell(2), 5);
    index.stopUsing();
    REQUIRE_FALSE(index.isUsable());
    index.clear();
    REQUIRE(index.isUsable());
    REQUIRE(index.findLastCellNotAbove(65535) == nullptr);
}

TEST_CASE("The closed list's index is never usable", "[pathfinder][open-list]") {
    OpenListCostIndex index;
    REQUIRE_FALSE(index.isUsable());
    index.clear();
    REQUIRE_FALSE(index.isUsable());
}
