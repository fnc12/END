#pragma once

#include <string>
#include <string_view>

namespace end_editor::agent {

    // Standard base64 (RFC 4648, with padding): a picture's bytes inside a JSON answer.
    class Base64Encoder {
      public:
        std::string encode(std::string_view bytes) const;
    };
}
