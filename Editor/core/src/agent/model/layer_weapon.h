#pragma once

#include <optional>
#include <string>

namespace end_editor::agent {

    // A weapon of a layer object: its slot, the weapon, whether it is the map's own copy, and its
    // primary damage when it has one.
    struct LayerWeapon {
        std::string slot;
        std::string weapon;
        bool mapWeapon = false;
        std::optional<double> damage;

        bool operator==(const LayerWeapon&) const = default;
    };
}
