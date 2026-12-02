#pragma once

#include <string>

namespace end_editor::agent {

    // A request that cannot be read: its HTTP status, error code and what is wrong.
    struct Refusal {
        int status = 400;
        std::string error;
        std::string message;
    };
}
