// ContainerSwallowRule: what a swallowed container's death does to what it holds (riders, a carried structure or
// turret). One test case per function, a section per branch. Only a SWALLOWED container death swallows its contents;
// every other death type leaves them to the container's own rules, as before.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include "GameLogic/Module/ContainerSwallowRule.h"

TEST_CASE("ContainerSwallowRule", "[swallowsContents]") {
    const ContainerSwallowRule containerSwallowRule;
    DamageInfoInput containerDeath;

    SECTION("every death type that existed before SWALLOWED: does not swallow, as before") {
        containerDeath.m_deathType = static_cast<DeathType>(GENERATE(range(int(DEATH_NORMAL), int(DEATH_SWALLOWED))));

        CHECK_FALSE(containerSwallowRule.swallowsContents(containerDeath));
    }

    SECTION("SWALLOWED: swallows") {
        containerDeath.m_deathType = DEATH_SWALLOWED;

        CHECK(containerSwallowRule.swallowsContents(containerDeath));
    }
}

TEST_CASE("ContainerSwallowRule", "[contentsDeath]") {
    const ContainerSwallowRule containerSwallowRule;
    const ThingTemplate* const creatureTemplate = reinterpret_cast<const ThingTemplate*>(0x1000);

    DamageInfoInput containerDeath;
    containerDeath.m_sourceID = static_cast<ObjectID>(42);
    containerDeath.m_sourceTemplate = creatureTemplate;
    containerDeath.m_sourcePlayerMask = 0x80;
    containerDeath.m_damageType = DAMAGE_CRUSH;
    containerDeath.m_damageStatusType = OBJECT_STATUS_STEALTHED;
    containerDeath.m_damageFXOverride = DAMAGE_FLAME;
    containerDeath.m_deathType = DEATH_SWALLOWED;
    containerDeath.m_amount = 5000.0f;
    containerDeath.m_kill = FALSE;
    containerDeath.m_shockWaveAmount = 1.0f;
    containerDeath.m_shockWaveRadius = 30.0f;

    const DamageInfoInput contentsDeath = containerSwallowRule.contentsDeath(containerDeath, 180.0f);

    // The container's killer is the rider's killer: the rider counts as lost to it.
    CHECK(contentsDeath.m_sourceID == static_cast<ObjectID>(42));
    CHECK(contentsDeath.m_sourceTemplate == creatureTemplate);
    CHECK(contentsDeath.m_sourcePlayerMask == 0x80);
    // A certain SWALLOWED death of the rider's own health, whatever the container's damage was.
    CHECK(contentsDeath.m_damageType == DAMAGE_UNRESISTABLE);
    CHECK(contentsDeath.m_deathType == DEATH_SWALLOWED);
    CHECK(contentsDeath.m_amount == 180.0f);
    CHECK(contentsDeath.m_kill == TRUE);
    // Nothing else of the container's damage reaches the rider.
    const DamageInfoInput defaults;
    CHECK(contentsDeath.m_damageStatusType == defaults.m_damageStatusType);
    CHECK(contentsDeath.m_damageFXOverride == defaults.m_damageFXOverride);
    CHECK(contentsDeath.m_shockWaveAmount == defaults.m_shockWaveAmount);
    CHECK(contentsDeath.m_shockWaveRadius == defaults.m_shockWaveRadius);
    CHECK(contentsDeath.m_shockWaveTaperOff == defaults.m_shockWaveTaperOff);
}
