// SwallowModulesRule: which objects need their own SWALLOWED modules and which die modules are them. One test case per
// function, a section per branch.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameLogic/Module/SwallowModulesRule.h"

namespace {
    const DeathTypeFlags swallowedOnly = setDeathTypeFlag(DEATH_TYPE_FLAGS_NONE, DEATH_SWALLOWED);
    const FXList* const deathFX = reinterpret_cast<const FXList*>(0x1000);
}

TEST_CASE("SwallowModulesRule", "[kindsNeedingSwallowModules]") {
    const SwallowModulesRule swallowModulesRule;

    const KindOfMaskType kinds = swallowModulesRule.kindsNeedingSwallowModules();

    SECTION("infantry, vehicles and portable structures") {
        CHECK(TEST_KINDOFMASK(kinds, KINDOF_INFANTRY));
        CHECK(TEST_KINDOFMASK(kinds, KINDOF_VEHICLE));
        CHECK(TEST_KINDOFMASK(kinds, KINDOF_PORTABLE_STRUCTURE));
    }

    SECTION("nothing else: aircraft are vehicles, structures and projectiles are never swallowed") {
        KindOfMaskType swallowedKinds;
        swallowedKinds.set(KINDOF_INFANTRY);
        swallowedKinds.set(KINDOF_VEHICLE);
        swallowedKinds.set(KINDOF_PORTABLE_STRUCTURE);

        CHECK(kinds == swallowedKinds);
        CHECK_FALSE(TEST_KINDOFMASK(kinds, GENERATE(KINDOF_AIRCRAFT, KINDOF_STRUCTURE, KINDOF_PROJECTILE)));
    }
}

TEST_CASE("SwallowModulesRule", "[removesSwallowedBody]") {
    const SwallowModulesRule swallowModulesRule;

    SECTION("a DestroyDie naming SWALLOWED") {
        const DeathTypeFlags deathTypes = GENERATE(swallowedOnly, swallowedOnly | DEATH_TYPE_FLAGS_ALL);

        CHECK(swallowModulesRule.removesSwallowedBody("DestroyDie", deathTypes));
    }

    SECTION("a DestroyDie without SWALLOWED: ALL leaves it out") {
        const DeathTypeFlags deathTypes = GENERATE(DEATH_TYPE_FLAGS_ALL, DEATH_TYPE_FLAGS_NONE);

        CHECK_FALSE(swallowModulesRule.removesSwallowedBody("DestroyDie", deathTypes));
    }

    SECTION("another class naming SWALLOWED") {
        const std::string moduleClassName = GENERATE("FXListDie", "SlowDeathBehavior", "CreateObjectDie", "destroydie");

        CHECK_FALSE(swallowModulesRule.removesSwallowedBody(moduleClassName, swallowedOnly));
    }
}

TEST_CASE("SwallowModulesRule", "[playsSwallowedSound]") {
    const SwallowModulesRule swallowModulesRule;

    SECTION("an FXListDie naming SWALLOWED, with an FX list") {
        CHECK(swallowModulesRule.playsSwallowedSound("FXListDie", swallowedOnly, deathFX));
    }

    SECTION("an FXListDie naming SWALLOWED, without an FX list") {
        CHECK_FALSE(swallowModulesRule.playsSwallowedSound("FXListDie", swallowedOnly, nullptr));
    }

    SECTION("an FXListDie without SWALLOWED: ALL leaves it out") {
        const DeathTypeFlags deathTypes = GENERATE(DEATH_TYPE_FLAGS_ALL, DEATH_TYPE_FLAGS_NONE);

        CHECK_FALSE(swallowModulesRule.playsSwallowedSound("FXListDie", deathTypes, deathFX));
    }

    SECTION("another class naming SWALLOWED") {
        const std::string moduleClassName = GENERATE("DestroyDie", "SlowDeathBehavior", "InstantDeathBehavior");

        CHECK_FALSE(swallowModulesRule.playsSwallowedSound(moduleClassName, swallowedOnly, deathFX));
    }
}
