// DeathTypeFlagsParser: the tokens of a DeathTypes line of the INI (INI::parseDeathTypeFlags reads every die module's
// line through it). One test case per function, a section per branch. SWALLOWED is outside ALL: the game's and the
// mods' existing lines (`ALL -CRUSHED -SPLATTED`) match the same deaths as before it existed.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include "Common/DeathTypeFlagsParser.h"
#include "Common/INI.h"

#include <initializer_list>
#include <string>
#include <string_view>

TEST_CASE("DeathTypeFlagsParser", "[applyToken]") {
    const DeathTypeFlagsParser deathTypeFlagsParser;

    SECTION("ALL: every death type but SWALLOWED, whatever came before") {
        const DeathTypeFlags startFlags = GENERATE(DEATH_TYPE_FLAGS_NONE, DEATH_TYPE_FLAGS_ALL, 0xffffffffU);
        const std::string token = GENERATE("ALL", "all");

        // Every death type that existed before SWALLOWED.
        const auto olderDeathType = static_cast<DeathType>(GENERATE(range(int(DEATH_NORMAL), int(DEATH_SWALLOWED))));

        const DeathTypeFlags deathTypeFlags = deathTypeFlagsParser.applyToken(startFlags, token);

        CHECK(deathTypeFlags == DEATH_TYPE_FLAGS_ALL);
        CHECK(getDeathTypeFlag(deathTypeFlags, olderDeathType));
        CHECK_FALSE(getDeathTypeFlag(deathTypeFlags, DEATH_SWALLOWED));
    }

    SECTION("NONE: no death type, whatever came before") {
        const DeathTypeFlags startFlags = GENERATE(DEATH_TYPE_FLAGS_NONE, DEATH_TYPE_FLAGS_ALL, 0xffffffffU);
        const std::string token = GENERATE("NONE", "none");

        CHECK(deathTypeFlagsParser.applyToken(startFlags, token) == DEATH_TYPE_FLAGS_NONE);
    }

    SECTION("+NAME adds the death type") {
        SECTION("SWALLOWED, to NONE and to ALL") {
            const DeathTypeFlags startFlags = GENERATE(DEATH_TYPE_FLAGS_NONE, DEATH_TYPE_FLAGS_ALL);

            const DeathTypeFlags deathTypeFlags = deathTypeFlagsParser.applyToken(startFlags, "+SWALLOWED");

            CHECK(deathTypeFlags == setDeathTypeFlag(startFlags, DEATH_SWALLOWED));
            CHECK(getDeathTypeFlag(deathTypeFlags, DEATH_SWALLOWED));
        }
        SECTION("any case of the name") {
            CHECK(deathTypeFlagsParser.applyToken(DEATH_TYPE_FLAGS_NONE, "+crushed") ==
                  setDeathTypeFlag(DEATH_TYPE_FLAGS_NONE, DEATH_CRUSHED));
        }
    }

    SECTION("-NAME removes the death type") {
        const DeathTypeFlags deathTypeFlags = deathTypeFlagsParser.applyToken(DEATH_TYPE_FLAGS_ALL, "-CRUSHED");

        CHECK(deathTypeFlags == clearDeathTypeFlag(DEATH_TYPE_FLAGS_ALL, DEATH_CRUSHED));
        CHECK_FALSE(getDeathTypeFlag(deathTypeFlags, DEATH_CRUSHED));
        CHECK(getDeathTypeFlag(deathTypeFlags, DEATH_NORMAL));
    }

    SECTION("a name after + or - that is no death type: an INI error") {
        const std::string token = GENERATE("+EATEN", "-EATEN", "+", "-");

        // INI's errors are enumerators of an unnamed enum: its type is another one in every translation unit, so the
        // test cannot catch it by type (the engine catches them with catch (...)).
        CHECK_THROWS(deathTypeFlagsParser.applyToken(DEATH_TYPE_FLAGS_ALL, token));
    }

    SECTION("a token of no form: an INI error") {
        const std::string token = GENERATE("SWALLOWED", "ALLX", "");

        CHECK_THROWS(deathTypeFlagsParser.applyToken(DEATH_TYPE_FLAGS_ALL, token));
    }
}

// Scenario test (not one function of the class): whole lines, token after token as INI::parseDeathTypeFlags reads
// them; the lines of the game's own INI keep their meaning and a module for swallows is written as the plan says.
TEST_CASE("DeathTypeFlagsParser", "[line]") {
    const DeathTypeFlagsParser deathTypeFlagsParser;
    const auto parseLine = [&deathTypeFlagsParser](std::initializer_list<std::string_view> tokens) {
        DeathTypeFlags deathTypeFlags = DEATH_TYPE_FLAGS_ALL;
        for (const std::string_view token: tokens) {
            deathTypeFlags = deathTypeFlagsParser.applyToken(deathTypeFlags, token);
        }
        return deathTypeFlags;
    };

    SECTION("ALL -CRUSHED -SPLATTED (a Humvee's wreck): neither those two nor SWALLOWED") {
        const DeathTypeFlags deathTypeFlags = parseLine({"ALL", "-CRUSHED", "-SPLATTED"});

        CHECK(getDeathTypeFlag(deathTypeFlags, DEATH_NORMAL));
        CHECK(getDeathTypeFlag(deathTypeFlags, DEATH_POISONED_GAMMA));
        CHECK_FALSE(getDeathTypeFlag(deathTypeFlags, DEATH_CRUSHED));
        CHECK_FALSE(getDeathTypeFlag(deathTypeFlags, DEATH_SPLATTED));
        CHECK_FALSE(getDeathTypeFlag(deathTypeFlags, DEATH_SWALLOWED));
    }

    SECTION("NONE +SWALLOWED (a module for swallows): SWALLOWED only") {
        CHECK(parseLine({"NONE", "+SWALLOWED"}) == setDeathTypeFlag(DEATH_TYPE_FLAGS_NONE, DEATH_SWALLOWED));
    }
}
