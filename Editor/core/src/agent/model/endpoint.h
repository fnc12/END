#pragma once

#include <string>

namespace end_editor::agent {

    // An endpoint GET / lists: its method, path, query and body ("" none).
    struct Endpoint {
        std::string method;
        std::string path;
        std::string query;
        std::string body;

        bool operator==(const Endpoint&) const = default;
    };
}
