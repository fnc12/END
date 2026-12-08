#pragma once

#include "end_online/loopback_request.h"

#include <optional>
#include <string_view>

namespace end_online {

    // Reads "GET /callback?code=...&state=... HTTP/1.1" (the request's head, up to the blank line) into
    // its method, path and decoded query. Nothing for anything malformed.
    class LoopbackRequestParser {
      public:
        std::optional<LoopbackRequest> parse(std::string_view requestHead) const;
    };

}
