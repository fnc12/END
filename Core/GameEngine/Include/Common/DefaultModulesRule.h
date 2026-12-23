#pragma once

#include "Common/INI.h"
#include "Common/ThingTemplate.h"

// What a module line of an Object block does to the modules the object copied from the default object
// (DefaultThingTemplate: ModuleTag_DefaultDestroyDie and the like). A plain module line of the object's own definition
// replaces the default modules of its kind; a module of an AddModule (RemoveModule, ReplaceModule) block is added to the
// object's modules, so the default ones stay. Before, an AddModule block of a file loaded over the game's data (not as
// overrides) cleared them too: an object whose only removal at death was the default DestroyDie lost it.
class DefaultModulesRule {
  public:
    // Whether a module line of this load type, read in this parsing mode, clears the modules copied from the default
    // object. An override load (a map's INI) never clears them: it must use AddModule, and its object is a copy.
    Bool clearsDefaultModules(INILoadType loadType, ModuleParseMode moduleParseMode) const;
};
