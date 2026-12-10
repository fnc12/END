#pragma once

#include "storage.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace end_editor::client {

    // Everything the Objects mode shows that changes with the open map's layer (status.objects_revision): the
    // object templates, every command set's 18 slots ("" empty), the command buttons by name, Armor.ini's armors, and
    // the open map's layer row, its objects' weapons and its notes.
    struct ObjectsData {
        std::vector<ObjectRow> objects;
        std::map<std::string, std::array<std::string, 18>> commandSets;
        std::map<std::string, CommandButtonRow> commandButtons;
        std::vector<std::string> armors;
        LayerRow layerRow;
        std::vector<LayerWeaponRow> layerWeapons;
        std::vector<LayerNoteRow> layerNotes;
    };
}
