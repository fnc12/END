#pragma once

#include "saved_failure.h"

#include <optional>
#include <string>

namespace etg {

    // A trigger's live state as a save game keeps it: by the trigger's name. Without on/off (a save that
    // did not hold it) the trigger is as a new game starts it.
    struct SavedTrigger {
        std::string name;
        std::optional<bool> on;
        std::optional<SavedFailure> failure;

        bool operator==(const SavedTrigger&) const = default;
    };
}
