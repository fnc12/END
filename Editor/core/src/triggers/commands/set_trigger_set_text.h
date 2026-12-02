#pragma once

#include "end_triggers/trigger_map.h"

namespace end_editor {

    // "triggers.set_all_text\t<etg text>": the whole set (categories, variables, start values,
    // triggers) replaced by its etg text, as GET /map/triggers.etg gives it; the triggers run in the
    // order the text has them. Parsed when the command is read: a text that does not parse is refused
    // with where.
    struct SetTriggerSetText {
        etg::TriggerMap triggerMap;
    };
}
