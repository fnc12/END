#pragma once

#include <cstdint>
#include <string>

namespace end_editor::agent {

    // A script of a group, as the group's answer names it.
    struct ScriptReference {
        std::int64_t id = 0;
        std::string name;
        std::string label;

        bool operator==(const ScriptReference&) const = default;
    };
}
