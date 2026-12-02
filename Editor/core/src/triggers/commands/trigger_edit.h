#pragma once

// The trigger commands, "triggers.*" (END-TRIGGERS-DESIGN.md 12.2), as typed values: read once at the
// C ABI boundary (TriggerCommandParser), run by MapTriggers. One undo step each.

#include "add_trigger_category.h"
#include "rename_trigger_category.h"
#include "delete_trigger_category.h"
#include "add_trigger.h"
#include "rename_trigger.h"
#include "delete_trigger.h"
#include "move_trigger.h"
#include "set_trigger_flags.h"
#include "set_trigger_comment.h"
#include "set_trigger_text.h"
#include "set_trigger_run_order.h"
#include "set_trigger_set_text.h"
#include "add_trigger_line.h"
#include "set_trigger_line.h"
#include "move_trigger_line.h"
#include "delete_trigger_line.h"
#include "enable_trigger_line.h"
#include "set_trigger_argument.h"
#include "add_trigger_variable.h"
#include "set_trigger_variable.h"
#include "delete_trigger_variable.h"
#include "set_predefined_initial.h"
#include "clear_predefined_initial.h"

#include <variant>

namespace end_editor {

    using TriggerEdit = std::variant<AddTriggerCategory,
                                     RenameTriggerCategory,
                                     DeleteTriggerCategory,
                                     AddTrigger,
                                     RenameTrigger,
                                     DeleteTrigger,
                                     MoveTrigger,
                                     SetTriggerFlags,
                                     SetTriggerComment,
                                     SetTriggerText,
                                     SetTriggerRunOrder,
                                     SetTriggerSetText,
                                     AddTriggerLine,
                                     SetTriggerLine,
                                     MoveTriggerLine,
                                     DeleteTriggerLine,
                                     EnableTriggerLine,
                                     SetTriggerArgument,
                                     AddTriggerVariable,
                                     SetTriggerVariable,
                                     DeleteTriggerVariable,
                                     SetPredefinedInitial,
                                     ClearPredefinedInitial>;
}
