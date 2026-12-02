#pragma once

#include <string>

namespace end_editor::agent {

    // GET /map/triggers/<name>: its text, lines with paths, phrases and parts.
    struct GetTrigger {
        std::string name;  // percent decoded
    };
}
