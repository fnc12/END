#pragma once

// The table "command_arguments": One argument of a command, typed: the value column of its data type is set (name: a template, upgrade, science or special power the integer names).

#include <cstdint>
#include <optional>
#include <string>

namespace replay_trace {

    struct CommandArgumentRow {
        std::int64_t commandSequence = 0;

        std::int64_t argumentIndex = 0;

        std::string dataType;

        std::optional<std::int64_t> integerValue;

        std::optional<double> realValue;

        std::optional<std::int64_t> objectID;

        std::optional<std::int64_t> x;

        std::optional<std::int64_t> y;

        std::optional<std::string> name;

        bool operator==(const CommandArgumentRow&) const = default;
    };
}
