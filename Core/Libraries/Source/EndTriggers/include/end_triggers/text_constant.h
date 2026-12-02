#pragma once

#include "text_kind.h"

#include <string>

namespace etg {

    // A text of the program, UTF-8. A text value is the index of one.
    struct TextConstant {
        TextKind textKind = TextKind::plain;
        std::string utf8;

        bool operator==(const TextConstant&) const = default;
    };
}
