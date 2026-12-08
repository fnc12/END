#pragma once

#include "process.h"
#include "program.h"
#include "saved_process.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace etg {

    // Turns a process into its saved form and back (END-TRIGGERS-DESIGN.md 9.8). A save game is loaded
    // with its own trigger set (the map it embeds), compiled by the build that loads it: when that build's
    // compiler or virtual machine is not the one that saved, the program differs (its hash covers the
    // virtual machine version) but the trigger set does not, and the state is restored by name: each
    // variable's value, each trigger's on/off and failed mark. When it cannot be (a variable or a trigger of
    // one side is not in the other, a variable changed its type, a text or a trigger a value names is gone)
    // the restore says why, and the save is refused.
    class ProcessMapper {
      public:
        // The saved form of a process of this program.
        SavedProcess save(const Program& program, std::string_view programHash, const Process& process) const;

        // A process saved by place (the save layout before the saved form: the values, then the triggers'
        // states, in the order of the program that ran it), named by this program's places. Only for the same
        // trigger set compiled again, which keeps its variables and triggers in file order; the counts must be
        // this program's. A failed mark's instruction stays the saved one: restore() keeps it only when the
        // program is the same.
        std::variant<SavedProcess, std::string> fromPlaces(const Program& program, std::string_view programHash,
                                                           const Process& placedProcess) const;

        // The process of this program from a saved one: the error when it cannot be mapped.
        std::variant<Process, std::string> restore(const Program& program, std::string_view programHash,
                                                   const SavedProcess& savedProcess) const;

      private:
        std::optional<std::uint32_t> findVariable(const Program& program, std::string_view name) const;

        std::optional<std::uint32_t> findTrigger(const Program& program, std::string_view name) const;

        std::optional<std::uint32_t> findText(const Program& program, const TextConstant& textConstant) const;

        // The instruction of the trigger a failed mark of another program stands at: the one written at the
        // same line path, else the trigger's first, else where its conditions start.
        std::uint32_t failureInstruction(const Program& program, std::uint32_t triggerIndex, std::string_view linePath) const;

        std::variant<std::int32_t, std::string> restoreValue(const Program& program, const SavedVariable& savedVariable) const;
    };
}
