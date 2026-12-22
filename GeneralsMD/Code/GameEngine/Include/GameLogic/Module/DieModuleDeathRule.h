#pragma once

#include "GameLogic/Damage.h"

// Whether a death reaches a die module, by what the module's class does (END-SANDWORM-PLAN.md 4.2). Object::onDie asks
// every die module (DieModuleInterface::appliesToDeath) before it calls it.
//   - Remains: what a death leaves or sets off (a wreck, a body, a pilot, debris, FX, an OCL, a weapon, mines). Every
//     death type that existed before SWALLOWED reaches such a module as it always did, and the module's onDie tests
//     its own DeathTypes as before; a SWALLOWED death reaches it only when its DeathTypes names SWALLOWED (and its
//     other conditions hold), so a swallowed object leaves nothing unless its INI says so.
//   - Bookkeeping: what keeps other engine state right (an upgrade given back, production refunded, riders, parked
//     aircraft, a tech building, slaves, a tunnel). Every death reaches it, SWALLOWED included.
class DieModuleDeathRule {
  public:
    // A remains module of a class that has no death types of its own (it never asks DieMuxData): as ALL.
    Bool callsRemainsWithoutDeathTypes(DeathType deathType) const;

    // A remains module with DieMuxData: `dieMuxDataApplies` is its DieMuxData's answer for this death.
    Bool callsRemains(DeathType deathType, Bool dieMuxDataApplies) const;

    // A bookkeeping module's own test of its DeathTypes: a SWALLOWED death always matches, whatever the line says,
    // because the module keeps engine state right for every death; the other death types as the line says.
    Bool bookkeepingMatchesDeathType(DeathType deathType, DeathTypeFlags deathTypes) const;
};
