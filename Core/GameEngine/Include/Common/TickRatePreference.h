#pragma once

#include "Common/UserPreferences.h"

#include <optional>

// The skirmish simulation tick rate a preference file sets (issue fbraz3/GeneralsX#281): the key TickRate, else
// GameSpeed, else SkirmishTickRate, the first present decides.
class TickRatePreference {
  public:
    // The tick rate in [5, 120], or none when neither key is present or the present one is not a positive number.
    std::optional<Int> find(const PreferenceMap& preferenceMap) const;
};
