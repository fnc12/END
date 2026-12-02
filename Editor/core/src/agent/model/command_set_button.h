#pragma once

#include <string>

namespace end_editor::agent {

    // A slot (1..18) of a command set and the button in it.
    struct CommandSetButton {
        int slot = 0;
        std::string button;

        bool operator==(const CommandSetButton&) const = default;
    };
}
