// DefaultModulesRule: whether a module line of an Object block clears the modules the object copied from the default
// object. One test case per function, a section per branch.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/DefaultModulesRule.h"

TEST_CASE("DefaultModulesRule", "[clearsDefaultModules]") {
    const DefaultModulesRule defaultModulesRule;

    SECTION("an override load never clears them, whatever the parsing mode") {
        const ModuleParseMode moduleParseMode = GENERATE(MODULEPARSE_NORMAL,
                                                         MODULEPARSE_ADD_REMOVE_REPLACE,
                                                         MODULEPARSE_INHERITABLE,
                                                         MODULEPARSE_OVERRIDEABLE_BY_LIKE_KIND);

        CHECK_FALSE(defaultModulesRule.clearsDefaultModules(INI_LOAD_CREATE_OVERRIDES, moduleParseMode));
    }

    SECTION("an AddModule block of any other load keeps them: its module is added") {
        const INILoadType loadType = GENERATE(INI_LOAD_OVERWRITE, INI_LOAD_MULTIFILE);

        CHECK_FALSE(defaultModulesRule.clearsDefaultModules(loadType, MODULEPARSE_ADD_REMOVE_REPLACE));
    }

    SECTION("the object's own module lines of any other load replace them") {
        const INILoadType loadType = GENERATE(INI_LOAD_OVERWRITE, INI_LOAD_MULTIFILE);
        const ModuleParseMode moduleParseMode =
            GENERATE(MODULEPARSE_NORMAL, MODULEPARSE_INHERITABLE, MODULEPARSE_OVERRIDEABLE_BY_LIKE_KIND);

        CHECK(defaultModulesRule.clearsDefaultModules(loadType, moduleParseMode));
    }
}
