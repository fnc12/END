#pragma once

#include <string>

namespace end_editor::agent {

    // GET /templates[?search=<text>]
    struct GetTemplates {
        std::string search;
    };
}
