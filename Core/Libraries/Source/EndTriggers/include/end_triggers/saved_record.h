#pragma once

#include "saved_field.h"

#include <string>
#include <vector>

namespace etg {

    // One record of the END triggers chunk of a save game (END-TRIGGERS-DESIGN.md 9.13): its kind by a stable
    // name ("process", "variable", "trigger") and its fields by name. The chunk is a list of them
    // (SavedRecordsCodec); a migration (SavedProcessMigrator) changes records of one save version into the next.
    struct SavedRecord {
        std::string kind;
        std::vector<SavedField> savedFields;

        bool operator==(const SavedRecord&) const = default;
    };
}
