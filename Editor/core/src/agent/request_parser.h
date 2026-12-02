#pragma once

#include "agent/method.h"
#include "agent/refusal.h"
#include "agent/request.h"

#include <string_view>
#include <variant>

namespace end_editor::agent {

    // Reads an HTTP request into a typed Request: the method, its target ("/path?query", percent
    // encoded) and its body; a Refusal (status, error code, message) when it cannot be read. A
    // RunCommand's text is a view of `body`.
    class RequestParser {
      public:
        std::variant<Request, Refusal> parse(Method method, std::string_view target, std::string_view body) const;
    };
}
