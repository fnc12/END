#pragma once

#include <string>
#include "end_triggers/trigger.h"

namespace end_editor {

    // "triggers.set_text\t<name>\t<text form>": the whole trigger replaced by its text (the text
    // view's Apply), parsed when the command is read: a text that does not parse is refused with
    // where.
    struct SetTriggerText {
        std::string name;
        etg::Trigger trigger;
    };
}
