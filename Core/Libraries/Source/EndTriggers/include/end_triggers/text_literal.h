#pragma once

#include <string>

namespace etg {

    // A text in quotes, UTF-8: plain text, or a name (an area, an object type, a string label).
    struct TextLiteral {
        std::string utf8;

        bool operator==(const TextLiteral&) const = default;
    };
}
