#pragma once

#include <cstdint>

namespace etg {

    // Where something is in a parsed text: the 1-based line and byte column, and the length in
    // bytes on that line. All 0 when it was not parsed (a tree built in code).
    struct SourceSpan {
        std::uint32_t line = 0;
        std::uint32_t column = 0;
        std::uint32_t length = 0;

        bool operator==(const SourceSpan&) const = default;
    };
}
