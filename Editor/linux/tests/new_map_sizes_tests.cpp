#include "model/new_map_sizes.h"

#include <catch2/catch_test_macros.hpp>

using namespace end_editor;
using namespace end_editor::client;

TEST_CASE("the New Map sizes are the presets that fit the border, then the largest side", "[new map]") {
    NewMapRow newMapRow;
    newMapRow.largestSide = 1024;
    newMapRow.sizePresets = "64,100,200,400";
    const NewMapSizes newMapSizes;
    CHECK(newMapSizes.sizes(newMapRow, 30) == std::vector<int>{64, 100, 200, 400, 964});
    CHECK(newMapSizes.sizes(newMapRow, 400) == std::vector<int>{64, 100, 200, 224});
    // A negative border counts as none; a border the map cannot hold leaves nothing.
    CHECK(newMapSizes.sizes(newMapRow, -5) == std::vector<int>{64, 100, 200, 400, 1024});
    CHECK(newMapSizes.sizes(newMapRow, 512).empty());
    // A preset that is not a number is skipped.
    newMapRow.sizePresets = "64,x,,100";
    CHECK(newMapSizes.sizes(newMapRow, 30) == std::vector<int>{64, 100, 964});
    // No game: nothing offered.
    CHECK(newMapSizes.sizes(NewMapRow{}, 30).empty());
}
