#pragma once

#include "highlight_kind.h"

#include <cstdint>

namespace etg {

    // A colored piece of the text form, where it is in three units at once so each client takes its
    // own: UTF-8 bytes (C++, GTK's line indexes), UTF-16 code units (NSString, .NET strings) and
    // Unicode characters (GTK's buffer offsets). Spaces, tabs and line breaks are in no token.
    struct HighlightToken {
        HighlightKind highlightKind = HighlightKind::error;
        std::uint32_t byteStart = 0;
        std::uint32_t byteLength = 0;
        std::uint32_t utf16Start = 0;
        std::uint32_t utf16Length = 0;
        std::uint32_t characterStart = 0;
        std::uint32_t characterLength = 0;

        bool operator==(const HighlightToken&) const = default;
    };
}
