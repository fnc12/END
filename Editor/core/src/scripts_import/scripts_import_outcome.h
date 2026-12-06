#pragma once

#include <string>

namespace end_editor {

    // What scripts.import did: the note for the user, and whether it changed the map (else `note` says why
    // nothing was imported; `refused` when the import was refused, not just empty).
    struct ScriptsImportOutcome {
        bool done = false;
        bool refused = false;
        std::string note;
    };
}
