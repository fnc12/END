#pragma once

#include "Common/UserPreferences.h"

#include <optional>

// The skirmish simulation tick rate a preference file sets (issue fbraz3/GeneralsX#281): the key TickRate, else
// SkirmishTickRate, the first present decides. The key GameSpeed is not read: other games and forks that share the
// user data folder write it with a different meaning (Zero Hour Reforged: the game speed in percent, GameSpeed = 100
// in Skirmish.ini made a skirmish step at 100 Hz).
class TickRatePreference {
  public:
    // The tick rate in [5, 120], or none when neither key is present or the present one is not a positive number.
    std::optional<Int> find(const PreferenceMap& preferenceMap) const;
};
