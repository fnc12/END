#pragma once

#include "game_set.h"
#include "range.h"
#include "value_type.h"

#include <optional>
#include <span>
#include <string_view>

namespace etg {

    // A predefined variable of the function table (END-TRIGGERS-DESIGN.md 8.1): a reference to a
    // live engine value, DepositAmount[objectType].
    struct PredefinedVariableEntry {
        std::string_view name{};  // CamelCase
        std::string_view category{};
        std::string_view displayName{};
        std::string_view hint{};
        ValueType valueType = ValueType::integer;
        std::span<const ValueType> keyValueTypes{};
        std::optional<Range> range{};  // a constant written outside it is an error, at run time too
        bool writable = true;
        GameSet gameSet = GameSet::both;
    };
}
