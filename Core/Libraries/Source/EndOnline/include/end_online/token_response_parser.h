#pragma once

#include "end_online/token_response.h"

#include <optional>
#include <string>
#include <string_view>

namespace end_online {

    class TokenResponseParser {
      public:
        // Nothing when the body is not a complete token answer.
        std::optional<TokenResponse> parse(std::string_view body) const;

        // The server's "error" text of a refused request, or empty.
        std::string errorText(std::string_view body) const;
    };

}
