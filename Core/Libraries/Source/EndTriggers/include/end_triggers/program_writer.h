#pragma once

// A program as bytes, the same on every platform (fixed widths, little endian, no padding): what the
// program's hash is computed over (the bytecode hash the tests compare across platforms, the save
// game's guard) and what the bytecode cache stores (ProgramReader reads it back).

#include "program.h"

#include <string>

namespace etg {

    class ProgramWriter {
      public:
        std::string write(const Program& program) const;

        // The SHA-256 of write(program), as 64 lowercase hex digits.
        std::string hash(const Program& program) const;
    };
}
