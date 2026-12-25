// TestMapListParser (Common/TestMapListParser.h): the -testMap settings' lists as their parts. Pure: no engine global.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapListParser.h"

#include <string>
#include <vector>

TEST_CASE("TestMapListParser", "[items]") {
    const TestMapListParser testMapListParser;

    SECTION("an empty list: no items") {
        CHECK(testMapListParser.items("").empty());
    }
    SECTION("items at the semicolons, empty ones kept, a trailing semicolon adds none") {
        const std::vector<std::string> expectedItems = {"FactionGLA", "", "Random"};

        CHECK(testMapListParser.items("FactionGLA;;Random;") == expectedItems);
    }
    SECTION("one item") {
        const std::vector<std::string> expectedItems = {"*"};

        CHECK(testMapListParser.items("*") == expectedItems);
    }
}

TEST_CASE("TestMapListParser", "[orders]") {
    const TestMapListParser testMapListParser;

    SECTION("an empty list: one order of one empty field") {
        const std::vector<std::vector<std::string>> expectedOrders = {{""}};

        CHECK(testMapListParser.orders("") == expectedOrders);
    }
    SECTION("orders at the semicolons, fields at the commas") {
        const std::vector<std::vector<std::string>> expectedOrders = {{"Factory", "Button", "30"},
                                                                      {"Dozer", "Construct", "40", "100", "200.5"}};

        CHECK(testMapListParser.orders("Factory,Button,30;Dozer,Construct,40,100,200.5") == expectedOrders);
    }
    SECTION("a trailing semicolon: an empty last order") {
        const std::vector<std::vector<std::string>> expectedOrders = {{"10"}, {""}};

        CHECK(testMapListParser.orders("10;") == expectedOrders);
    }
}

TEST_CASE("TestMapListParser", "[names]") {
    const TestMapListParser testMapListParser;

    SECTION("an empty list: no names") {
        CHECK(testMapListParser.names("").empty());
    }
    SECTION("names at the plus signs") {
        const std::vector<std::string> expectedNames = {"Ranger1", "Ranger2", "Tank"};

        CHECK(testMapListParser.names("Ranger1+Ranger2+Tank") == expectedNames);
    }
}
