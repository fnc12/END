#pragma once

// One instruction of the compiled program (END-TRIGGERS-DESIGN.md 9.6): a register machine over a
// flat array of instructions, like SQLite's VDBE. Registers and variables are int32 cells (the
// checker has proven the types: booleans are 0/1, an object its object ID, a text an index into the
// program's text constants, an area, an object type or a player a linked value, a fixed number its Q16.16
// value); jumps name an
// instruction index. Each kind of instruction is a struct of its own; the operation is one of them.

#include "apply_binary_operator.h"
#include "apply_fixed_operator.h"
#include "apply_unary_operator.h"
#include "call_function.h"
#include "halt.h"
#include "jump.h"
#include "jump_if_false.h"
#include "jump_if_true.h"
#include "load_event_response.h"
#include "load_integer.h"
#include "load_link.h"
#include "load_predefined_variable.h"
#include "load_variable.h"
#include "store_predefined_variable.h"
#include "store_variable.h"
#include "suspend.h"

#include <cstdint>
#include <variant>

namespace etg {

    using Operation = std::variant<LoadInteger,
                                   LoadLink,
                                   LoadVariable,
                                   StoreVariable,
                                   LoadPredefinedVariable,
                                   StorePredefinedVariable,
                                   LoadEventResponse,
                                   ApplyBinaryOperator,
                                   ApplyUnaryOperator,
                                   Jump,
                                   JumpIfFalse,
                                   JumpIfTrue,
                                   CallFunction,
                                   Halt,
                                   ApplyFixedOperator,
                                   Suspend>;

    struct Instruction {
        Operation operation;
        std::uint32_t sourceIndex = 0;  // where it was written: Program::instructionSources

        bool operator==(const Instruction&) const = default;
    };
}
