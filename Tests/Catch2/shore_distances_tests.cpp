// GeneralsX @bugfix fnc12 15/12/2026 Each water cell's distance to the shore
// (Core/GameEngine/Include/GameLogic/Pathfinder/ShoreDistances.h), the ships' clearance: the owner's Bay of Pigs playtest of
// 15/12/2026, ships sailed along the coasts on the beach because the pathfinder took a ship as a point on the water cells.
#include <catch2/catch_all.hpp>

#include "Common/GameType.h"
#include "GameLogic/Pathfinder/ShoreDistances.h"

#include <string>
#include <vector>

namespace {
    /// A map from text rows, top row first: '#' land, '.' water. The extent starts at (lowX, lowY).
    struct TextMap {
        IRegion2D extent{};
        std::vector<UnsignedByte> water;
    };

    TextMap makeMap(const std::vector<std::string>& rows, Int lowX = 0, Int lowY = 0) {
        TextMap map;
        const Int width = static_cast<Int>(rows.front().size());
        const Int height = static_cast<Int>(rows.size());
        map.extent.lo.x = lowX;
        map.extent.lo.y = lowY;
        map.extent.hi.x = lowX + width - 1;
        map.extent.hi.y = lowY + height - 1;
        for (Int x = 0; x < width; ++x) {
            for (Int y = 0; y < height; ++y) {
                const char cell = rows.at(static_cast<size_t>(height - 1 - y)).at(static_cast<size_t>(x));
                map.water.push_back(cell == '.' ? 1 : 0);
            }
        }
        return map;
    }
}

TEST_CASE("A cell's shore distance is the Chebyshev distance to the nearest land cell", "[pathfinder][shore]") {
    const TextMap map = makeMap({
        "..........",
        "..........",
        "..........",
        "....#.....",
        "..........",
        "..........",
    });
    ShoreDistances shoreDistances;
    shoreDistances.compute(map.extent, map.water);
    // The land cell is at (4, 2).
    CHECK(shoreDistances.distance(4, 2) == 0);
    CHECK(shoreDistances.distance(5, 3) == 1);  // diagonal
    CHECK(shoreDistances.distance(3, 2) == 1);
    CHECK(shoreDistances.distance(6, 4) == 2);
    CHECK(shoreDistances.distance(4, 5) == 3);
    CHECK(shoreDistances.distance(9, 0) == 5);
    CHECK(shoreDistances.distance(0, 5) == 4);
}

TEST_CASE("The map's edge is no shore and the distances stop at the maximum", "[pathfinder][shore]") {
    std::vector<std::string> rows(40, std::string(40, '.'));
    const TextMap map = makeMap(rows, 3, 7);
    ShoreDistances shoreDistances;
    shoreDistances.compute(map.extent, map.water);
    CHECK(shoreDistances.distance(3, 7) == ShoreDistances::maximumDistance);
    CHECK(shoreDistances.distance(20, 20) == ShoreDistances::maximumDistance);
    // Outside the extent: far from any shore.
    CHECK(shoreDistances.distance(0, 0) == ShoreDistances::maximumDistance);
    CHECK(shoreDistances.distance(100, 100) == ShoreDistances::maximumDistance);
}

TEST_CASE("A diagonal coast: the cells along it are near the shore, those further out are not", "[pathfinder][shore]") {
    // Land below the diagonal, as Bay of Pigs' coasts at 45 degrees on the pathfinder's grid.
    std::vector<std::string> rows;
    for (Int row = 0; row < 12; ++row) {
        std::string text;
        for (Int column = 0; column < 12; ++column) {
            const Int y = 11 - row;
            text.push_back(column + y < 8 ? '#' : '.');
        }
        rows.push_back(text);
    }
    const TextMap map = makeMap(rows);
    ShoreDistances shoreDistances;
    shoreDistances.compute(map.extent, map.water);
    CHECK(shoreDistances.distance(4, 4) == 1);  // the first water cells along the coast
    CHECK(shoreDistances.distance(5, 5) == 2);
    CHECK(shoreDistances.distance(6, 6) == 3);
    CHECK(shoreDistances.distance(2, 2) == 0);  // land
}

TEST_CASE("A narrow channel's middle is its half width from the shore", "[pathfinder][shore]") {
    const TextMap map = makeMap({
        "#######",
        ".......",
        ".......",
        ".......",
        ".......",
        ".......",
        "#######",
    });
    ShoreDistances shoreDistances;
    shoreDistances.compute(map.extent, map.water);
    CHECK(shoreDistances.distance(3, 3) == 3);
    CHECK(shoreDistances.distance(3, 1) == 1);
    CHECK(shoreDistances.distance(3, 5) == 1);
}

TEST_CASE("Water given for another extent leaves no distances", "[pathfinder][shore]") {
    IRegion2D extent{};
    extent.hi.x = 3;
    extent.hi.y = 3;
    ShoreDistances shoreDistances;
    shoreDistances.compute(extent, std::vector<UnsignedByte>(3, 1));
    CHECK(shoreDistances.distance(1, 1) == ShoreDistances::maximumDistance);
}
