#pragma once

#include "commands/import_scripts.h"
#include "scripts_file.h"
#include "scripts_import_outcome.h"

#include <string_view>

namespace end_editor {

    class MapDocument;

    // scripts.import: WorldBuilder's Script dialog Import (ScriptDialog::OnLoad) on the open map, as one
    // SidesList edit of the document (one undo step). Differences from WorldBuilder, where it asks or
    // guesses: a list for a player the map lacks and a team whose owner the map lacks refuse the import
    // (WorldBuilder drops the scripts with a message and asks for an owner); objects, polygon triggers and
    // waypoint links in the file refuse it (not supported yet).
    class ScriptsImporter {
      public:
        ScriptsImportOutcome run(const ImportScripts& importScripts, MapDocument& document) const;
        // The same with the file already read.
        ScriptsImportOutcome
        importFile(const ScriptsFile& scriptsFile, std::string_view player, MapDocument& document) const;
    };
}
