#pragma once

#include <optional>

namespace end_editor {

    // An end of a ramp: a ground point (world units) and its height, the ground's there when none.
    struct RampEnd {
        float x = 0;
        float y = 0;
        std::optional<float> z;

        bool operator==(const RampEnd&) const = default;
    };
}
