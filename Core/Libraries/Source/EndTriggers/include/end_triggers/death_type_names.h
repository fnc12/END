#pragma once

#include <array>
#include <string_view>

namespace etg {

    // The engine's DeathType names, in the order of its DeathType (Damage.h, TheDeathNames): how an
    // object died, the death type of the damage that killed it. The index of a name is its DeathType.
    // The game checks at a map load that its own list is the same.
    inline constexpr auto deathTypeNames = std::to_array<std::string_view>({
        "NORMAL",  "NONE",     "CRUSHED", "BURNED",    "EXPLODED", "POISONED",      "TOPPLED",
        "FLOODED", "SUICIDED", "LASERED", "DETONATED", "SPLATTED", "POISONED_BETA", "EXTRA_2",
        "EXTRA_3", "EXTRA_4",  "EXTRA_5", "EXTRA_6",   "EXTRA_7",  "EXTRA_8",       "POISONED_GAMMA", "SWALLOWED",
    });
}
