#pragma once

#include <string>
#include <vector>

namespace end_editor {

    // One player's script list of a script file (ScriptList), as the chunks are in the file: each
    // Script and ScriptGroup chunk whole (its 10-byte header and data), in file order.
    struct ScriptsFileList {
        std::vector<std::string> scripts;
        std::vector<std::string> groups;
    };
}
