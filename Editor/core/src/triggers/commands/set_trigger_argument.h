#pragma once

#include <string>
#include "../argument_path.h"
#include "end_triggers/expression.h"
#include "end_triggers/spanned.h"

namespace end_editor {

    // "triggers.arg.set\t<name>\t<argument path>\t<expression>": one argument (at any depth)
    // replaced by an expression, parsed when the command is read.
    struct SetTriggerArgument {
        std::string name;
        ArgumentPath argumentPath;
        etg::Spanned<etg::Expression> expression;
    };
}
