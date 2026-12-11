#pragma once

#include <cstdint>

namespace etg {

    // The version of the END triggers chunk of a save game this build writes (EndTriggers::xfer's XferVersion),
    // END-TRIGGERS-DESIGN.md 9.13. 2: the process by place. 3: the process by names in a fixed layout, the
    // value type and the runtime error kind as their enumerators' numbers. 4: records of named fields
    // (SavedRecord), every kind and enumeration by its name. A new version adds one step to SavedProcessMigrator
    // (from the version before it to it); a save of any older version runs the steps from its own one in order.
    inline constexpr std::uint32_t savedProcessVersion = 4;

    // The oldest version a migration starts from (version 1 was written only by dev builds).
    inline constexpr std::uint32_t oldestSavedProcessVersion = 2;
}
