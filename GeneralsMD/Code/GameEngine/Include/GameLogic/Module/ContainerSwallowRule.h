#pragma once

#include "GameLogic/Damage.h"

// What a container's death does to what it holds when the container is swallowed (END-SANDWORM-PLAN.md 4.3): every
// rider, and a Helix's or an Overlord's carried structure or turret, dies a SWALLOWED death of its own from the same
// killer, whatever the container's DamagePercentToUnits says, so each counts as lost and leaves nothing behind. Every
// other death type leaves the riders to the container's own rules, exactly as before.
class ContainerSwallowRule {
  public:
    // Whether the container's death swallows what it holds.
    Bool swallowsContents(const DamageInfoInput& containerDeath) const;

    // The death one held object dies: SWALLOWED, unresistable and certain (it kills whatever the body), from the
    // container's killer. `maxHealth` is the held object's, as Object::kill deals it.
    DamageInfoInput contentsDeath(const DamageInfoInput& containerDeath, Real maxHealth) const;
};
