#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/DefaultModulesRule.h"

Bool DefaultModulesRule::clearsDefaultModules(INILoadType loadType, ModuleParseMode moduleParseMode) const {
    if (loadType == INI_LOAD_CREATE_OVERRIDES) {
        return FALSE;
    }
    return moduleParseMode != MODULEPARSE_ADD_REMOVE_REPLACE;
}
