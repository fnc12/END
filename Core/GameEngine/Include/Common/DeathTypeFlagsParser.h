#pragma once

#include "GameLogic/Damage.h"

#include <string_view>

// A DeathTypes line of the INI (a die module's, `DeathTypes = ALL -CRUSHED -SPLATTED`), read one token at a time:
// ALL, NONE, +NAME, -NAME, NAME a DeathType name (TheDeathNames, any case). ALL is DEATH_TYPE_FLAGS_ALL, every
// death type but SWALLOWED, so a module matches a swallow only when its line names it: `NONE +SWALLOWED`.
class DeathTypeFlagsParser {
  public:
    // The flags after one token of the line. Throws INI_INVALID_DATA for a name that is no death type and
    // INI_UNKNOWN_TOKEN for a token of no form above, as INI::parseDeathTypeFlags always did.
    DeathTypeFlags applyToken(DeathTypeFlags deathTypeFlags, std::string_view token) const;
};
