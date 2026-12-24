// MapIniLayer: what a map's INI changed in a store, kept and put back when its game ends (END-SANDWORM-PLAN.md 3.6).
// One test case per function, a section per branch; the store is a plain map of strings by key.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <string>
#include <unordered_map>

#include <catch2/catch_test_macros.hpp>

#include "Common/MapIniLayer.h"

namespace {
    using Entries = std::unordered_map<int, std::string>;

    Entries gameEntries() {
        return Entries{{1, "game armor"}, {2, "other armor"}};
    }
}

TEST_CASE("MapIniLayer", "[keep]") {
    MapIniLayer<Entries> mapIniLayer;
    Entries entries = gameEntries();

    SECTION("an entry of the game: its value as it was first, a second keep changes nothing") {
        mapIniLayer.keep(entries, 1);
        entries.at(1) = "map armor";
        mapIniLayer.keep(entries, 1);
        entries.at(1) = "map armor again";

        mapIniLayer.restore(entries);

        CHECK(entries == gameEntries());
    }

    SECTION("an entry the map adds: kept as absent") {
        mapIniLayer.keep(entries, 3);
        entries[3] = "map's own armor";

        mapIniLayer.restore(entries);

        CHECK(entries == gameEntries());
    }

    SECTION("a keep alone changes nothing in the store") {
        mapIniLayer.keep(entries, 1);
        mapIniLayer.keep(entries, 3);

        CHECK(entries == gameEntries());
        CHECK_FALSE(mapIniLayer.isEmpty());
    }
}

TEST_CASE("MapIniLayer", "[restore]") {
    MapIniLayer<Entries> mapIniLayer;
    Entries entries = gameEntries();

    SECTION("a changed entry gets its value back in place: a pointer to it stays valid") {
        const std::string* gameArmor = &entries.at(1);
        mapIniLayer.keep(entries, 1);
        entries.at(1) = "map armor";

        mapIniLayer.restore(entries);

        CHECK(&entries.at(1) == gameArmor);
        CHECK(*gameArmor == "game armor");
    }

    SECTION("an added entry is erased") {
        mapIniLayer.keep(entries, 3);
        entries[3] = "map's own armor";

        mapIniLayer.restore(entries);

        CHECK(entries.find(3) == entries.end());
    }

    SECTION("a kept entry erased since is inserted again") {
        mapIniLayer.keep(entries, 2);
        entries.erase(2);

        mapIniLayer.restore(entries);

        CHECK(entries == gameEntries());
    }

    SECTION("the layer is empty after it: a second restore changes nothing") {
        mapIniLayer.keep(entries, 1);
        entries.at(1) = "map armor";
        mapIniLayer.restore(entries);
        entries.at(1) = "the next map's armor";

        mapIniLayer.restore(entries);

        CHECK(mapIniLayer.isEmpty());
        CHECK(entries.at(1) == "the next map's armor");
    }

    SECTION("nothing kept: the store stays as it is") {
        mapIniLayer.restore(entries);

        CHECK(entries == gameEntries());
    }
}

TEST_CASE("MapIniLayer", "[isEmpty]") {
    MapIniLayer<Entries> mapIniLayer;
    const Entries entries = gameEntries();

    SECTION("a new layer is empty") {
        CHECK(mapIniLayer.isEmpty());
    }

    SECTION("a kept entry makes it not empty") {
        mapIniLayer.keep(entries, 1);

        CHECK_FALSE(mapIniLayer.isEmpty());
    }
}
