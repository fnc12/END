#pragma once

#include <string>

namespace end_editor::agent {

    // GET /triggers/functions[?search=<text>]
    struct GetTriggerFunctions {
        std::string search;
    };
}
