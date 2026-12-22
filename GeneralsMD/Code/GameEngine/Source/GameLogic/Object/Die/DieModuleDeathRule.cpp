#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Module/DieModuleDeathRule.h"

Bool DieModuleDeathRule::callsRemainsWithoutDeathTypes(DeathType deathType) const {
    return getDeathTypeFlag(DEATH_TYPE_FLAGS_ALL, deathType);
}

Bool DieModuleDeathRule::callsRemains(DeathType deathType, Bool dieMuxDataApplies) const {
    if (deathType == DEATH_SWALLOWED) {
        return dieMuxDataApplies;
    }
    return true;
}

Bool DieModuleDeathRule::bookkeepingMatchesDeathType(DeathType deathType, DeathTypeFlags deathTypes) const {
    if (deathType == DEATH_SWALLOWED) {
        return true;
    }
    return getDeathTypeFlag(deathTypes, deathType);
}
