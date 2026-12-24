#pragma once

// map_rules: the rules of a map as a whole, one row per rule (name, value), in name order. A map without a rule
// plays as the engine always has. MapRuleNames lists the rules and their values.

#include <string>

namespace end_map {

    struct MapRuleRow {
        std::string key;

        std::string value;

        bool operator==(const MapRuleRow&) const = default;
    };
}
