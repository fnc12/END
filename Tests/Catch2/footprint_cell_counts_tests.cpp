// GeneralsX @performance fnc12 14/12/2026 How many cells of a footprint matter to a path search
// (Core/GameEngine/Include/GameLogic/Pathfinder/FootprintCellCounts.h). A wrong count would let a unit through cells
// with units on them, so every rectangle's count must equal counting the cells one by one.
#include <catch2/catch_all.hpp>

#include "Common/GameType.h"
#include "GameLogic/Pathfinder/FootprintCellCounts.h"

#include <vector>

namespace {
    constexpr Int width = 37;

    constexpr Int height = 23;

    constexpr ObjectID battleshipID = static_cast<ObjectID>(17);

    IRegion2D makeExtent() {
        IRegion2D extent;
        extent.lo.x = 0;
        extent.lo.y = 0;
        extent.hi.x = width - 1;
        extent.hi.y = height - 1;
        return extent;
    }

    /// A map of cell bits (movement and destination), the same on every platform.
    class CellBits {
      public:
        CellBits() {
            UnsignedInt state = 99u;
            for (Int cell = 0; cell < width * height; ++cell) {
                state = state * 1664525u + 1013904223u;
                const UnsignedInt number = (state >> 8) % 10;
                UnsignedInt cellBits = 0;
                if (number == 0) {
                    cellBits |= FootprintCellCounts::cellMattersToMovement;
                }
                if (number <= 1) {
                    cellBits |= FootprintCellCounts::cellMattersToDestination;
                }
                this->bits.push_back(cellBits);
            }
        }

        UnsignedInt at(Int x, Int y) const {
            return this->bits.at(static_cast<size_t>(x * height + y));
        }

        UnsignedInt count(UnsignedInt bit, Int loX, Int loY, Int hiX, Int hiY) const {
            UnsignedInt total = 0;
            for (Int x = loX; x <= hiX; ++x) {
                for (Int y = loY; y <= hiY; ++y) {
                    total += (this->at(x, y) & bit) ? 1u : 0u;
                }
            }
            return total;
        }

      private:
        std::vector<UnsignedInt> bits;
    };
}

TEST_CASE("Every rectangle's counts equal counting its cells", "[pathfinder][footprint]") {
    const CellBits cellBits;
    FootprintCellCounts counts;
    counts.beginSearch();
    counts.make(makeExtent(), battleshipID, INVALID_ID, [&cellBits](Int x, Int y) {
        return cellBits.at(x, y);
    });
    for (Int loX = 0; loX < width; loX += 3) {
        for (Int loY = 0; loY < height; loY += 2) {
            for (Int size = 1; size <= 13; size += 4) {
                const Int hiX = loX + size - 1;
                const Int hiY = loY + size - 1;
                if (hiX >= width || hiY >= height) {
                    REQUIRE_FALSE(counts.covers(battleshipID, INVALID_ID, loX, loY, hiX, hiY));
                    continue;
                }
                REQUIRE(counts.covers(battleshipID, INVALID_ID, loX, loY, hiX, hiY));
                REQUIRE(counts.countCellsMatteringToMovement(loX, loY, hiX, hiY) ==
                        cellBits.count(FootprintCellCounts::cellMattersToMovement, loX, loY, hiX, hiY));
                REQUIRE(counts.countCellsMatteringToDestination(loX, loY, hiX, hiY) ==
                        cellBits.count(FootprintCellCounts::cellMattersToDestination, loX, loY, hiX, hiY));
            }
        }
    }
}

TEST_CASE("The counts answer only for the object they were made for, in their search", "[pathfinder][footprint]") {
    FootprintCellCounts counts;
    counts.beginSearch();
    REQUIRE_FALSE(counts.covers(battleshipID, INVALID_ID, 0, 0, 1, 1));
    counts.make(makeExtent(), battleshipID, INVALID_ID, [](Int, Int) {
        return 0u;
    });
    REQUIRE(counts.covers(battleshipID, INVALID_ID, 0, 0, 1, 1));
    REQUIRE_FALSE(counts.covers(static_cast<ObjectID>(18), INVALID_ID, 0, 0, 1, 1));
    REQUIRE_FALSE(counts.covers(battleshipID, static_cast<ObjectID>(40), 0, 0, 1, 1));
    REQUIRE_FALSE(counts.covers(battleshipID, INVALID_ID, -1, 0, 1, 1));
    REQUIRE_FALSE(counts.covers(battleshipID, INVALID_ID, 1, 1, 0, 0));  // empty
    counts.endSearch();
    REQUIRE_FALSE(counts.covers(battleshipID, INVALID_ID, 0, 0, 1, 1));
}

TEST_CASE("A search makes the counts once, after its questions looked at enough cells", "[pathfinder][footprint]") {
    FootprintCellCounts counts;
    counts.beginSearch();
    const Int cellsInExtent = width * height;
    int questions = 0;
    while (!counts.shouldMake(cellsInExtent, 169)) {
        ++questions;
        REQUIRE(questions < cellsInExtent);
    }
    REQUIRE(questions > 0);
    counts.make(makeExtent(), battleshipID, INVALID_ID, [](Int, Int) {
        return 0u;
    });
    REQUIRE_FALSE(counts.shouldMake(cellsInExtent, 169));

    counts.beginSearch();  // a small search that never asks enough never makes them
    REQUIRE_FALSE(counts.shouldMake(cellsInExtent, 1));
    REQUIRE_FALSE(counts.covers(battleshipID, INVALID_ID, 0, 0, 1, 1));
}
