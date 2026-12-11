#pragma once

#include "program.h"
#include "save_refusal.h"
#include "saved_record.h"

#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace etg {

    // Brings the records of an END triggers chunk of any older save version up to this build's
    // (savedProcessVersion), one step per version, run as a chain: a version 2 save takes step 2 (to version 3)
    // and then step 3 (to version 4). A future version N + 1 adds its step N here. The program is the one compiled
    // now from the save's own trigger set (step 2 names the places of a version 2 save with it).
    class SavedProcessMigrator {
      public:
        std::variant<std::vector<SavedRecord>, SaveRefusal>
        migrate(std::vector<SavedRecord> savedRecords, std::uint32_t version, const Program& program) const;

      private:
        // 2 to 3: the variables and triggers saved by place get the names of the program's places (the same trigger
        // set compiled again keeps its file order; the counts must be the program's). Version 2 kept no type and
        // no line path.
        std::optional<SaveRefusal> fromVersion2(std::vector<SavedRecord>& savedRecords, const Program& program) const;

        // 3 to 4: value_type_index and failure_kind_index (the enumerators' numbers of version 3) become the names
        // type and failure_kind, by the enumerations as version 3 had them.
        std::optional<SaveRefusal> fromVersion3(std::vector<SavedRecord>& savedRecords) const;
    };
}
