#pragma once

#include "argument_step_kind.h"

#include <cstddef>

namespace end_editor {

    // One step of an argument path; the index only for "argument/<n>" and "key/<n>".
    struct ArgumentStep {
        ArgumentStepKind argumentStepKind = ArgumentStepKind::argument;
        std::size_t index = 0;

        bool operator==(const ArgumentStep&) const = default;
    };
}
