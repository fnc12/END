#pragma once

// The tag byte in front of each value of the canonical content stream (content_digester.h).

#include <cstdint>

namespace end_map {

    enum class CanonicalValueTag : std::uint8_t {
        integer = 1,
        text = 2,
        blob = 3,
    };
}
