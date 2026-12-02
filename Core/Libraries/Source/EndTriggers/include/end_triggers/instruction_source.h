#pragma once

#include "source_span.h"

#include <cstdint>
#include <optional>
#include <string>

namespace etg {

    // Where the code of an instruction was written, for runtime error messages: the trigger (none for
    // the start values of the variables and predefined variables), the line path (actions/2/then/0,
    // variables/1, initials/0), the span in the trigger's own text (the map file's row; in the row's
    // text for a start value) and the canonical text of the expression or line.
    struct InstructionSource {
        std::optional<std::uint32_t> triggerIndex;
        std::string linePath;
        SourceSpan sourceSpan;
        std::string text;

        bool operator==(const InstructionSource&) const = default;
    };
}
