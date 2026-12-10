#pragma once

#include <functional>
#include <string>

namespace end_editor::client {

    // One step of the UI check: what it does with the window (as a user would), then what must become true within
    // its time; `detail` says what was seen when it did not.
    struct UiCheckStep {
        std::string name;
        std::function<void()> act;
        std::function<bool()> done;
        int timeoutMilliseconds = 30000;
        std::function<std::string()> detail;
    };
}
