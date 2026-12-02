#pragma once

#include "engine_functions.h"
#include "links.h"
#include "program.h"

namespace etg {

    // Resolves a program's link requests through the engine, in their order: the Links of this load.
    class Linker {
      public:
        Links link(const Program& program, EngineFunctions& engineFunctions) const;
    };
}
