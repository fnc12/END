#pragma once

#include "side_scripts_insertion.h"

#include <cstdint>
#include <string>
#include <vector>

namespace end_editor {

    // What an import adds to a SidesList chunk: teams (their dictionaries, encoded with the map's name ids)
    // after its own, and scripts and groups in front of players' script lists.
    struct SidesListInsertion {
        std::string teams;
        std::int32_t teamCount = 0;
        std::vector<SideScriptsInsertion> sideScripts;
    };
}
