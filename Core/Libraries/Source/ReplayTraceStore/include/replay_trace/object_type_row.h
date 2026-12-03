#pragma once

// The table "object_types": An object type (ThingTemplate) the trace met.

#include <cstdint>
#include <string>

namespace replay_trace {

    struct ObjectTypeRow {
        std::int64_t typeID = 0;

        std::string name;

        std::int64_t buildCost = 0;

        bool operator==(const ObjectTypeRow&) const = default;
    };
}
