#pragma once

#include <string>

namespace etg {

    // A "//" line: its text after "// ", without a line break. It means nothing to the game; it is
    // kept so that the text prints back as it was. A line of code turned off is a comment.
    struct Comment {
        std::string text;

        bool operator==(const Comment&) const = default;
    };
}
