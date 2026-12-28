#pragma once

#include "process.h"
#include "program.h"
#include "restored_process.h"
#include "saved_process.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace etg {

    // Turns a process into its saved form and back (END-TRIGGERS-DESIGN.md 9.8, 9.13). A save game is loaded
    // with its own trigger set (the map it embeds), compiled by the build that loads it: when that build's
    // compiler or virtual machine is not the one that saved, the program differs (its hash covers the
    // virtual machine version) but the trigger set does not, and the state is restored by name: each
    // variable's value, each trigger's on/off and failed mark, each run that waits (by its trigger's name and its
    // wait's line path). What the save does not hold (a variable or a trigger of the program it has no record of, a
    // value or an on/off it lacks) takes the new game's value.
    // What the program does not have (a variable or a trigger only in the save, a variable of another type, a run
    // waiting at a line that is no wait) is refused with the reason.
    class ProcessMapper {
      public:
        // The saved form of a process of this program.
        SavedProcess save(const Program& program, std::string_view programHash, const Process& process) const;

        // The process of this program from a saved one, on top of the process a new game of it starts with (the
        // virtual machine's start: the initial values, each trigger on as the trigger set says); the error when the
        // save holds what the program does not have.
        std::variant<RestoredProcess, std::string> restore(const Program& program,
                                                           std::string_view programHash,
                                                           const SavedProcess& savedProcess,
                                                           const Process& newGameProcess) const;

      private:
        std::optional<std::uint32_t> findVariable(const Program& program, std::string_view name) const;

        std::optional<std::uint32_t> findTrigger(const Program& program, std::string_view name) const;

        // The wait (the Suspend instruction) written at that line path of the trigger; none when there is none.
        std::optional<std::uint32_t>
        findWait(const Program& program, std::uint32_t triggerIndex, std::string_view linePath) const;

        // The instruction of the trigger a failed mark of another program stands at: the one written at the
        // same line path, else the trigger's first, else where its conditions start.
        std::uint32_t
        failureInstruction(const Program& program, std::uint32_t triggerIndex, std::string_view linePath) const;
    };
}
