#pragma once

#include "saved_failure.h"

#include <optional>
#include <string>

namespace etg {

    // A trigger's live state as a save game keeps it: by the trigger's name.
    struct SavedTrigger {
        std::string name;
        bool on = true;
        std::optional<SavedFailure> failure;

        bool operator==(const SavedTrigger&) const = default;
    };
}
