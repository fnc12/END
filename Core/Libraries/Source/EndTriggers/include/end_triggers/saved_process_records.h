#pragma once

#include "process.h"
#include "save_refusal.h"
#include "saved_process.h"
#include "saved_record.h"

#include <string_view>
#include <variant>
#include <vector>

namespace etg {

    // A saved process as records of named fields and back (END-TRIGGERS-DESIGN.md 9.13). The records of the
    // current version (savedProcessVersion):
    //   process:  program_hash (text), map_initialized (boolean)
    //   variable: name (text), type (text: integer, boolean, player, ...), value (integer)
    //   trigger:  name (text), on (boolean), and when it failed: failure_kind (text: overflow, division_by_zero,
    //             ...), failure_frame, failure_instruction (integers), failure_line_path (text),
    //             failure_first_operand, failure_second_operand (integers)
    //   suspended_run: trigger (text: its name), line_path (text: its wait's), resume_frame, object, killer, death_type,
    //             kill_scored, attacker, attacking_player, player (integers: the event's responses), one per run that
    //             waits,
    //             in the order they were suspended (END-SANDWORM-PLAN.md 7)
    // Only process.map_initialized, the names and a suspended run's trigger, line path and frame are required: a
    // missing variable type is not checked, a missing value or on/off takes the new game's, missing failure details
    // are 0 or empty, missing responses those of no event. A record kind or a field this build does not know is
    // refused (a newer build wrote it).
    class SavedProcessRecords {
      public:
        std::vector<SavedRecord> records(const SavedProcess& savedProcess) const;

        std::variant<SavedProcess, SaveRefusal> savedProcess(const std::vector<SavedRecord>& savedRecords) const;

        // The records of a process as save version 2 held it: by place (no names), the hash of its program.
        std::vector<SavedRecord> version2Records(std::string_view programHash, const Process& placedProcess) const;

        // The records of a process as save version 3 held it: by names, the value type and the runtime error kind as
        // the numbers of their enumerators then (the reader of that layout casts the saved bytes unchecked; step 3
        // of SavedProcessMigrator names them).
        std::vector<SavedRecord> version3Records(const SavedProcess& version3Process) const;
    };
}
