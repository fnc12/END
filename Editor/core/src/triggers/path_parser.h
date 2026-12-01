#pragma once

#include "argument_path.h"
#include "line_path.h"

#include <optional>
#include <string_view>

namespace end_editor {

    // Reads the paths of the trigger commands (line_path.h, argument_path.h). None when the text is
    // not such a path; whether the trigger has the line is checked when the edit runs.
    class PathParser {
      public:
        std::optional<LinePath> parseLinePath(std::string_view text) const;

        std::optional<ArgumentPath> parseArgumentPath(std::string_view text) const;
    };
}
