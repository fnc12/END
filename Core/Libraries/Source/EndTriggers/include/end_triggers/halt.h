#pragma once

namespace etg {

    // The end of a run.
    struct Halt {
        bool operator==(const Halt&) const = default;
    };
}
