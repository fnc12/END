// ArmorStore's map INI layer (END-SANDWORM-PLAN.md 3.6): an Armor block of a map's INI changes the armor for its game
// only. One test case per function, a section per branch. The store is made alone (no subsystem list); the armors are
// filled as INI::initFromINI would, through setDamageCoefficient.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameLogic/Armor.h"

namespace {
    const NameKeyType gameArmorKey = static_cast<NameKeyType>(101);
    const NameKeyType mapArmorKey = static_cast<NameKeyType>(102);

    Real smallArmsDamage(const ArmorStore& armorStore, NameKeyType nameKey) {
        const ArmorTemplate* armorTemplate = armorStore.findArmorTemplate(nameKey);
        REQUIRE(armorTemplate != nullptr);
        return armorTemplate->adjustDamage(DAMAGE_SMALL_ARMS, 100.0f);
    }
}

TEST_CASE("ArmorStore", "[defineArmorTemplate]") {
    ArmorStore armorStore;
    armorStore.defineArmorTemplate(gameArmorKey, INI_LOAD_OVERWRITE).setDamageCoefficient(DAMAGE_SMALL_ARMS, 0.5f);

    SECTION("the game's INI: the armor, cleared, as before") {
        ArmorTemplate& armorTemplate = armorStore.defineArmorTemplate(gameArmorKey, INI_LOAD_OVERWRITE);

        CHECK(&armorTemplate == armorStore.findArmorTemplate(gameArmorKey));
        CHECK(smallArmsDamage(armorStore, gameArmorKey) == 100.0f);
    }

    SECTION("the game's INI is never kept: a restore leaves its armor") {
        const INILoadType loadType = GENERATE(INI_LOAD_OVERWRITE, INI_LOAD_MULTIFILE);
        armorStore.defineArmorTemplate(gameArmorKey, loadType).setDamageCoefficient(DAMAGE_SMALL_ARMS, 0.25f);

        armorStore.restoreMapIniLayer();

        CHECK(smallArmsDamage(armorStore, gameArmorKey) == 25.0f);
    }

    SECTION("a map's INI: the same armor, cleared, for the map to fill") {
        const ArmorTemplate* gameArmor = armorStore.findArmorTemplate(gameArmorKey);

        ArmorTemplate& armorTemplate = armorStore.defineArmorTemplate(gameArmorKey, INI_LOAD_CREATE_OVERRIDES);
        armorTemplate.setDamageCoefficient(DAMAGE_SMALL_ARMS, 0.1f);

        CHECK(&armorTemplate == gameArmor);
        CHECK(smallArmsDamage(armorStore, gameArmorKey) == 10.0f);
    }
}

TEST_CASE("ArmorStore", "[restoreMapIniLayer]") {
    ArmorStore armorStore;
    armorStore.defineArmorTemplate(gameArmorKey, INI_LOAD_OVERWRITE).setDamageCoefficient(DAMAGE_SMALL_ARMS, 0.5f);
    const ArmorTemplate* gameArmor = armorStore.findArmorTemplate(gameArmorKey);

    SECTION("an armor of the game the map redefined: the game's, in place") {
        armorStore.defineArmorTemplate(gameArmorKey, INI_LOAD_CREATE_OVERRIDES)
            .setDamageCoefficient(DAMAGE_SMALL_ARMS, 0.1f);
        armorStore.defineArmorTemplate(gameArmorKey, INI_LOAD_CREATE_OVERRIDES)
            .setDamageCoefficient(DAMAGE_SMALL_ARMS, 0.2f);

        armorStore.restoreMapIniLayer();

        CHECK(armorStore.findArmorTemplate(gameArmorKey) == gameArmor);
        CHECK(smallArmsDamage(armorStore, gameArmorKey) == 50.0f);
    }

    SECTION("an armor the map added: gone") {
        armorStore.defineArmorTemplate(mapArmorKey, INI_LOAD_CREATE_OVERRIDES)
            .setDamageCoefficient(DAMAGE_SMALL_ARMS, 0.1f);

        armorStore.restoreMapIniLayer();

        CHECK(armorStore.findArmorTemplate(mapArmorKey) == nullptr);
        CHECK(smallArmsDamage(armorStore, gameArmorKey) == 50.0f);
    }

    SECTION("a map that changed no armor: the store as it was") {
        armorStore.restoreMapIniLayer();

        CHECK(armorStore.findArmorTemplate(gameArmorKey) == gameArmor);
        CHECK(smallArmsDamage(armorStore, gameArmorKey) == 50.0f);
        CHECK(armorStore.findArmorTemplate(mapArmorKey) == nullptr);
    }
}
