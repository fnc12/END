#pragma once

#include <string>

namespace end_editor {

    // "scripts.import\t<file.scb>[\t<player>]": WorldBuilder's Script dialog Import (ScriptDialog::OnLoad):
    // the scripts, script groups and teams of a script file (.scb, what WorldBuilder exports and the game's
    // SkirmishScripts.scb is) added to the open map. Each script list of the file goes to the map's player of
    // the same name; a file of one list goes to `player` when it is given (WorldBuilder: the player selected
    // in the dialog), and must be given for a list named "**SELECTION**". One undo step.
    struct ImportScripts {
        std::string path;
        std::string player;
    };
}
