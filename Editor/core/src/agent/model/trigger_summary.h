#pragma once

#include <string>

namespace end_editor::agent {

    // A trigger of the map as the list shows it (map_triggers): its settings and counts; `failed`:
    // the last test play reported a runtime error of it.
    struct TriggerSummary {
        std::string name;
        std::string category;
        bool enabled = true;
        bool initiallyOn = true;
        std::string comment;
        int events = 0;
        int conditions = 0;
        int actions = 0;
        int errors = 0;
        bool purple = true;
        bool failed = false;

        bool operator==(const TriggerSummary&) const = default;
    };
}
