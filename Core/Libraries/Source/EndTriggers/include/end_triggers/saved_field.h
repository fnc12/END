#pragma once

#include "saved_value.h"

#include <string>

namespace etg {

    // One field of a saved record, by its stable name ("name", "on", "failure_kind"): a reader finds a field by
    // its name, never by its place, so a field added later is only missing from an older save (its record
    // takes the new game's value), and a field this build does not know is reported by name.
    struct SavedField {
        std::string name;
        SavedValue savedValue;

        bool operator==(const SavedField&) const = default;
    };
}
