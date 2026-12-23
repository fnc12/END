#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/ObjectDefinitionRule.h"

Bool ObjectDefinitionRule::createsMissingObject(INILoadType loadType) const {
    return loadType != INI_LOAD_MULTIFILE;
}

Bool ObjectDefinitionRule::isDuplicateDefinition(INILoadType loadType) const {
    return loadType != INI_LOAD_CREATE_OVERRIDES && loadType != INI_LOAD_MULTIFILE;
}
