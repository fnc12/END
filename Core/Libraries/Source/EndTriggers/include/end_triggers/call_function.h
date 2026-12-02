#pragma once

#include "function_id.h"

#include <cstdint>

namespace etg {

    // r[target] = a function of the table on r[firstArgument .. firstArgument + argumentCount): a
    // value or an action (its result is 0). An argument outside its parameter's range is a runtime
    // error. The virtual machine computes the builtins itself, the engine the others
    // (EngineFunctions).
    struct CallFunction {
        FunctionId functionId = 0;
        std::uint32_t firstArgumentRegister = 0;
        std::uint32_t argumentCount = 0;
        std::uint32_t targetRegister = 0;

        bool operator==(const CallFunction&) const = default;
    };
}
