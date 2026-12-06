#pragma once

#include <cstddef>
#include <string>

namespace end_editor {

    // What goes into one player's script list of a SidesList: Script chunks and ScriptGroup chunks, each
    // run of chunks already in the map's name ids, put in front of the list's own (WorldBuilder's import).
    struct SideScriptsInsertion {
        std::size_t side = 0;  // the player's index in the SidesList (its ScriptList's index too)
        std::string scripts;
        std::string groups;
    };
}
