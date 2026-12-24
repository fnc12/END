#pragma once

#include "Common/INI.h"

// What an Object block does with the name it gives, by the load type of its file.
class ObjectDefinitionRule {
  public:
    // Whether a block naming an existing object is a duplicate definition (the debug build reports it). Neither an
    // override (INI_LOAD_CREATE_OVERRIDES: a map's INI) nor a continuation (INI_LOAD_MULTIFILE) is one.
    Bool isDuplicateDefinition(INILoadType loadType) const;
};
