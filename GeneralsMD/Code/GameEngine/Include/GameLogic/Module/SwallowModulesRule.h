#pragma once

#include <string_view>

#include "Common/KindOf.h"
#include "GameLogic/Damage.h"

class FXList;

// What a swallow needs of an object's own modules (END-SANDWORM-PLAN.md 4.2). No die module that leaves remains takes
// SWALLOWED unless its DeathTypes names it, so every infantry and vehicle gets two of its own in END's data
// (Data\INI\EndSwallowedModules.ini): a DestroyDie that removes the body at once and an FXListDie that plays its sound,
// the infantry's own death voice or the vehicles' crunch. A portable structure (an Overlord's cannon, swallowed with its
// carrier, 4.3) gets the DestroyDie: an object that dies with no module removing it stays on the map. The content test
// (-testMapSwallowModules) asks this rule.
class SwallowModulesRule {
  public:
    // The kinds of object that need the DestroyDie, any one of them: infantry, vehicles (aircraft included) and
    // portable structures.
    KindOfMaskType kindsNeedingSwallowModules() const;

    // Whether a die module of this class and these death types removes the body at a swallow: a DestroyDie whose
    // DeathTypes names SWALLOWED.
    Bool removesSwallowedBody(std::string_view moduleClassName, DeathTypeFlags deathTypes) const;

    // Whether a die module of this class, these death types and this FX list plays a sound at a swallow: an FXListDie
    // whose DeathTypes names SWALLOWED, with an FX list.
    Bool playsSwallowedSound(std::string_view moduleClassName, DeathTypeFlags deathTypes, const FXList* deathFX) const;
};
