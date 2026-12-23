#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Module/SwallowModulesRule.h"

KindOfMaskType SwallowModulesRule::kindsNeedingSwallowModules() const {
    KindOfMaskType kinds;
    kinds.set(KINDOF_INFANTRY);
    kinds.set(KINDOF_VEHICLE);
    kinds.set(KINDOF_PORTABLE_STRUCTURE);
    return kinds;
}

Bool SwallowModulesRule::removesSwallowedBody(std::string_view moduleClassName, DeathTypeFlags deathTypes) const {
    return moduleClassName == "DestroyDie" && getDeathTypeFlag(deathTypes, DEATH_SWALLOWED);
}

Bool SwallowModulesRule::playsSwallowedSound(std::string_view moduleClassName,
                                             DeathTypeFlags deathTypes,
                                             const FXList* deathFX) const {
    return moduleClassName == "FXListDie" && getDeathTypeFlag(deathTypes, DEATH_SWALLOWED) && deathFX != nullptr;
}
