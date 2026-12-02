#pragma once

#include <string>

namespace end_editor::commands {

    // "play.read_log\t<path>": the END trigger errors of a game's output file (a test play's
    // play.log, or the output of a game started by hand) as the last test play's, instead of the
    // ones there were (END-TRIGGERS-DESIGN.md 10.3). Map.play does the same with its own play.log.
    struct ReadPlayLog {
        std::string path;
    };
}
