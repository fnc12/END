#pragma once

#include <string>

namespace end_editor::agent {

    // The preview's model row without its pose: "model" of a state.
    struct ModelState {
        std::string name;
        std::string state;
        std::string message;
        std::string animation;

        bool operator==(const ModelState&) const = default;
    };
}
