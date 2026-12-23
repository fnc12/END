// ObjectDefinitionRule: what an Object block does with its name by the load type of its file. One test case per
// function, a section per branch.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/ObjectDefinitionRule.h"

TEST_CASE("ObjectDefinitionRule", "[createsMissingObject]") {
    const ObjectDefinitionRule objectDefinitionRule;

    SECTION("a continuation names only objects defined before: a missing one is an error") {
        CHECK_FALSE(objectDefinitionRule.createsMissingObject(INI_LOAD_MULTIFILE));
    }

    SECTION("the game's data and a map's INI create the objects they define") {
        const INILoadType loadType = GENERATE(INI_LOAD_OVERWRITE, INI_LOAD_CREATE_OVERRIDES);

        CHECK(objectDefinitionRule.createsMissingObject(loadType));
    }
}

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
