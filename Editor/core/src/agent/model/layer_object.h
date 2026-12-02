#pragma once

#include "agent/model/command_set_button.h"
#include "agent/model/layer_weapon.h"

#include <array>
#include <string>
#include <vector>

namespace end_editor::agent {

    // An object the map itself defines or changes (its map.ini), with its weapons and the buttons of
    // its command set.
    struct LayerObject {
        std::string name;
        std::string layer;
        std::string parent;
        std::string displayText;
        std::string model;
        std::string commandSet;
        int buildCost = 0;
        double buildTime = 0;
        double scale = 1;
        std::array<double, 3> tint{1, 1, 1};
        double maxHealth = 0;
        std::string armor;
        std::string mapChanged;
        std::string changedSlots;
        std::vector<LayerWeapon> layerWeapons;
        std::vector<CommandSetButton> commandSetButtons;

        bool operator==(const LayerObject&) const = default;
    };
}
