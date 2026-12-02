#pragma once

#include <cstdint>
#include <string>

namespace end_editor::agent {

    // The Play button's last run (the play row): "play" of a state.
    struct PlayState {
        std::string state;
        std::string message;
        std::string mapPath;
        int exitCode = 0;
        std::int64_t runs = 0;

        bool operator==(const PlayState&) const = default;
    };
}
