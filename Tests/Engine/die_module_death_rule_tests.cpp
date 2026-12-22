// DieModuleDeathRule: whether a death reaches a die module (Object::onDie asks every die module before it calls it).
// One test case per function, a section per branch. Every death type that existed before SWALLOWED reaches a module
// as before, so the game's deaths do not change; SWALLOWED is held back from the remains modules unless their
// DeathTypes name it, and reaches every bookkeeping module.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include "GameLogic/Module/DieModuleDeathRule.h"

TEST_CASE("DieModuleDeathRule", "[callsRemainsWithoutDeathTypes]") {
    const DieModuleDeathRule dieModuleDeathRule;

    SECTION("every death type that existed before SWALLOWED: called, as before") {
        const auto deathType = static_cast<DeathType>(GENERATE(range(int(DEATH_NORMAL), int(DEATH_SWALLOWED))));

        CHECK(dieModuleDeathRule.callsRemainsWithoutDeathTypes(deathType));
    }

    SECTION("SWALLOWED: not called") {
        CHECK_FALSE(dieModuleDeathRule.callsRemainsWithoutDeathTypes(DEATH_SWALLOWED));
    }
}

TEST_CASE("DieModuleDeathRule", "[callsRemains]") {
    const DieModuleDeathRule dieModuleDeathRule;

    SECTION("an older death type: called whatever the DieMuxData says (the module's onDie tests it, as before)") {
        const auto deathType = static_cast<DeathType>(GENERATE(range(int(DEATH_NORMAL), int(DEATH_SWALLOWED))));
        const Bool dieMuxDataApplies = GENERATE(true, false);

        CHECK(dieModuleDeathRule.callsRemains(deathType, dieMuxDataApplies));
    }

    SECTION("SWALLOWED: called only when the DieMuxData applies") {
        const Bool dieMuxDataApplies = GENERATE(true, false);

        CHECK(dieModuleDeathRule.callsRemains(DEATH_SWALLOWED, dieMuxDataApplies) == dieMuxDataApplies);
    }
}

TEST_CASE("DieModuleDeathRule", "[bookkeepingMatchesDeathType]") {
    const DieModuleDeathRule dieModuleDeathRule;

    SECTION("SWALLOWED: matches whatever the death types are") {
        const DeathTypeFlags deathTypes = GENERATE(DEATH_TYPE_FLAGS_ALL,
                                                   DEATH_TYPE_FLAGS_NONE,
                                                   setDeathTypeFlag(DEATH_TYPE_FLAGS_NONE, DEATH_CRUSHED),
                                                   setDeathTypeFlag(DEATH_TYPE_FLAGS_NONE, DEATH_SWALLOWED));

        CHECK(dieModuleDeathRule.bookkeepingMatchesDeathType(DEATH_SWALLOWED, deathTypes));
    }

    SECTION("an older death type: as the death types say") {
        const auto deathType = static_cast<DeathType>(GENERATE(range(int(DEATH_NORMAL), int(DEATH_SWALLOWED))));

        CHECK(dieModuleDeathRule.bookkeepingMatchesDeathType(deathType, DEATH_TYPE_FLAGS_ALL));
        CHECK_FALSE(dieModuleDeathRule.bookkeepingMatchesDeathType(deathType, DEATH_TYPE_FLAGS_NONE));
        CHECK(dieModuleDeathRule.bookkeepingMatchesDeathType(deathType,
                                                             setDeathTypeFlag(DEATH_TYPE_FLAGS_NONE, deathType)));
        CHECK_FALSE(
            dieModuleDeathRule.bookkeepingMatchesDeathType(deathType,
                                                           clearDeathTypeFlag(DEATH_TYPE_FLAGS_ALL, deathType)));
    }
}
