#pragma once

// The compiler (END-TRIGGERS-DESIGN.md 9.6): a checked trigger set into a Program. It runs at map
// load in the engine, after the checker (the editor never plays a set with errors, and the engine
// refuses one); it assumes a set without checker errors and throws std::logic_error on what the
// checker does not let through. Deterministic: the same set compiles to the same program on every
// platform (no unordered containers, no pointers in it).
//
// The code of a trigger: its conditions (each a jump to the end when false: the list is AND-ed and
// stops at the first false one), then its actions, then a halt. and/or jump past their right
// operand (short-circuit), if/else jump around their blocks. Constant calls of engine functions
// (area("X"), object_type("X"), start_player(1)) become link requests; texts and labels text
// constants; trigger("X") the trigger's index. The start values of the variables and of the
// predefined variables are one more piece of code, run once when the process starts.

#include "function_table.h"
#include "program.h"
#include "trigger_map.h"

namespace etg {

    class Compiler {
      public:
        explicit Compiler(const FunctionTable& functionTable = builtInFunctionTable());

        Program compile(const TriggerMap& triggerMap) const;

      private:
        const FunctionTable& functionTable;
    };
}
