#pragma once

#include <string>

namespace end_editor::agent {

    // An object template of the game or the map: GET /templates.
    struct TemplateEntry {
        std::string name;
        std::string side;
        std::string kindOf;
        std::string editorSorting;
        std::string buildable;
        std::string model;

        bool operator==(const TemplateEntry&) const = default;
    };
}
