#pragma once

#include "scripts_file.h"

#include <string_view>

namespace end_editor {

    // Reads a script file (.scb) the way WorldBuilder's Script dialog imports one (ScriptDialog::OnLoad and
    // its Parse...DataChunk functions). Scripts and groups are kept as their chunks' bytes, still with the
    // file's name ids (ScriptChunkTranslator moves them to a map's).
    class ScriptsFileReader {
      public:
        // Throws ChunkError when the file is not one or is damaged.
        ScriptsFile read(std::string_view bytes) const;
    };
}
