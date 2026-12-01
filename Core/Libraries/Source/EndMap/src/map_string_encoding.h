#pragma once

#include <cstdint>

namespace end_map {

    // How the bytes of a map.str are characters (END-TRIGGERS-DESIGN.md 7.13).
    enum class MapStringEncoding : std::uint8_t {
        // No byte order mark: each byte is one character U+0000..U+00FF, as the engine has always
        // shown it (translateCopy).
        legacy,
        // The file starts with the UTF-8 byte order mark EF BB BF: its bytes are UTF-8.
        utf8,
    };
}
