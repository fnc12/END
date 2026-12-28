#pragma once

// Which tables and columns a file of a format version has, as the reader checks and reads it.

#include <cstdint>

namespace end_map {

    enum class SchemaLayout : std::uint8_t {
        // Version 1, or a version 2 file of before 18/12/2026: map_info without minimum_end_version.
        withoutMinimumEndVersion,
        // Version 2: map_info with minimum_end_version.
        withMinimumEndVersion,
        // Version 3: map_info with minimum_end_version, map_slots and map_rules.
        withSlotRules,
        // Version 4 and above: as version 3, map_slots with starting_money.
        withStartingMoney,
    };
}
