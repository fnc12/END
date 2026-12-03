#pragma once

// The table "object_type_kind_of": One KindOf of an object type.

#include <cstdint>
#include <string>

namespace replay_trace {

    struct ObjectTypeKindOfRow {
        std::int64_t typeID = 0;

        std::string kindOf;

        bool operator==(const ObjectTypeKindOfRow&) const = default;
    };
}
