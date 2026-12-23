#pragma once

#include "Common/INI.h"

// What an Object block does with the name it gives, by the load type of its file. A file loaded INI_LOAD_MULTIFILE
// continues objects defined before it: the object it names must exist. Before, a name that existed nowhere (a typo, an
// object of another game or mod) silently made a new object of only that block's lines.
class ObjectDefinitionRule {
  public:
    // Whether a block naming an object that does not exist creates it. False for a continuation (INI_LOAD_MULTIFILE):
    // the load fails instead.
    Bool createsMissingObject(INILoadType loadType) const;

    // Whether a block naming an existing object is a duplicate definition (the debug build reports it). Neither an
    // override (INI_LOAD_CREATE_OVERRIDES: a map's INI) nor a continuation (INI_LOAD_MULTIFILE) is one.
    Bool isDuplicateDefinition(INILoadType loadType) const;
};
