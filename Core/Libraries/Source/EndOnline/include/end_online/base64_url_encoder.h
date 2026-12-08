#pragma once

#include <string>
#include <string_view>

namespace end_online {

    // base64url without padding (RFC 4648 section 5), as PKCE uses it.
    class Base64UrlEncoder {
      public:
        std::string encode(std::string_view bytes) const;
    };

}
