// AsciiString::compareNoCase over a std::string_view: the text need not be terminated, only the view's characters
// count.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/AsciiString.h"

#include <string>
#include <string_view>
#include <tuple>

TEST_CASE("AsciiString", "[compareNoCase]") {
    const AsciiString text("FactionAmerica");

    SECTION("the same text in another case: equal") {
        // Catch prints a generated value; it has no printer of std::string_view here, so the values are strings.
        const std::string other =
            GENERATE(std::string("FactionAmerica"), std::string("factionamerica"), std::string("FACTIONAMERICA"));

        REQUIRE(text.compareNoCase(std::string_view(other)) == 0);
    }

    SECTION("a view into a longer text: only its characters count") {
        constexpr std::string_view list = "FactionAmerica;FactionChina";

        REQUIRE(text.compareNoCase(list.substr(0, 14)) == 0);
        REQUIRE(text.compareNoCase(list) < 0);
    }

    SECTION("a text that differs: ordered as _stricmp orders it") {
        const auto [other, expectedSign] = GENERATE(std::tuple(std::string("FactionChina"), -1),
                                                    std::tuple(std::string("factionGLA"), -1),
                                                    std::tuple(std::string("Faction"), 1),
                                                    std::tuple(std::string("FactionAmericaBoss"), -1),
                                                    std::tuple(std::string(), 1));
        const int result = text.compareNoCase(std::string_view(other));

        REQUIRE((result > 0 ? 1 : -1) == expectedSign);
        REQUIRE((result > 0) == (_stricmp(text.str(), other.c_str()) > 0));
    }

    SECTION("an empty AsciiString: equal to an empty text, less than any other") {
        const AsciiString empty;

        REQUIRE(empty.compareNoCase(std::string_view()) == 0);
        REQUIRE(empty.compareNoCase(std::string_view("a")) < 0);
    }
}
