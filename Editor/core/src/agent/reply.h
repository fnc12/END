#pragma once

#include <string>

namespace end_editor::agent {

    // An answer to send: its HTTP status and JSON text.
    struct Reply {
        int status = 200;
        std::string body;

        bool operator==(const Reply&) const = default;
    };
}
