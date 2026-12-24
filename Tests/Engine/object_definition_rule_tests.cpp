// ObjectDefinitionRule: what an Object block does with its name by the load type of its file. A section per branch.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/ObjectDefinitionRule.h"

TEST_CASE("ObjectDefinitionRule", "[isDuplicateDefinition]") {
    const ObjectDefinitionRule objectDefinitionRule;

    SECTION("an override or a continuation of an existing object is no duplicate") {
        const INILoadType loadType = GENERATE(INI_LOAD_CREATE_OVERRIDES, INI_LOAD_MULTIFILE);

        CHECK_FALSE(objectDefinitionRule.isDuplicateDefinition(loadType));
    }

    SECTION("the game's data defining an existing object again is one") {
        const INILoadType loadType = GENERATE(INI_LOAD_OVERWRITE, INI_LOAD_INVALID);

        CHECK(objectDefinitionRule.isDuplicateDefinition(loadType));
    }
}
