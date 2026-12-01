#pragma once

// trigger_categories: the trigger set's categories (folders) in order.

#include <cstdint>
#include <string>

namespace end_map {

    struct TriggerCategoryRow {
        std::int64_t position = 0;

        std::string name;

        bool operator==(const TriggerCategoryRow&) const = default;
    };
}
