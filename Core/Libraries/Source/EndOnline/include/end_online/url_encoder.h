#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace end_online {

    // Percent-encoding of one URL query value (RFC 3986: everything but A-Z a-z 0-9 - . _ ~).
    class UrlEncoder {
      public:
        std::string encode(std::string_view text) const;

        // Nothing for a malformed escape; "+" stays "+" (it is not a form).
        std::optional<std::string> decode(std::string_view text) const;
    };

}
