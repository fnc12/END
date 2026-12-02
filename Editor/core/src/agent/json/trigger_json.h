#pragma once

#include "agent/json/json.h"
#include "agent/model/predefined_variable.h"
#include "agent/model/trigger_category.h"
#include "agent/model/trigger_detail.h"
#include "agent/model/trigger_line.h"
#include "agent/model/trigger_line_error.h"
#include "agent/model/trigger_overview.h"
#include "agent/model/trigger_part.h"
#include "agent/model/trigger_run_error.h"
#include "agent/model/trigger_set_error.h"
#include "agent/model/trigger_summary.h"
#include "agent/model/trigger_variable.h"

// The open map's END triggers (END-TRIGGERS-DESIGN.md 12.2): GET /map/triggers and
// /map/triggers/<name>.
namespace end_editor::agent {

    void to_json(Json& json, const TriggerCategory& triggerCategory);

    void from_json(const Json& json, TriggerCategory& triggerCategory);

    void to_json(Json& json, const TriggerSummary& triggerSummary);

    void from_json(const Json& json, TriggerSummary& triggerSummary);

    void to_json(Json& json, const TriggerVariable& triggerVariable);

    void from_json(const Json& json, TriggerVariable& triggerVariable);

    void to_json(Json& json, const PredefinedVariable& predefinedVariable);

    void from_json(const Json& json, PredefinedVariable& predefinedVariable);

    void to_json(Json& json, const TriggerSetError& triggerSetError);

    void from_json(const Json& json, TriggerSetError& triggerSetError);

    void to_json(Json& json, const TriggerRunError& triggerRunError);

    void from_json(const Json& json, TriggerRunError& triggerRunError);

    // "categories", "triggers", "variables", "predefined", "errors", "run_errors".
    void to_json(Json& json, const TriggerOverview& triggerOverview);

    void from_json(const Json& json, TriggerOverview& triggerOverview);

    // "path", "type", "slot" and "text_form" only for a piece of an argument (a path).
    void to_json(Json& json, const TriggerPart& triggerPart);

    void from_json(const Json& json, TriggerPart& triggerPart);

    void to_json(Json& json, const TriggerLine& triggerLine);

    void from_json(const Json& json, TriggerLine& triggerLine);

    void to_json(Json& json, const TriggerLineError& triggerLineError);

    void from_json(const Json& json, TriggerLineError& triggerLineError);

    // Its fields, "lines", "error_list", "failed", "run_errors".
    void to_json(Json& json, const TriggerDetail& triggerDetail);

    void from_json(const Json& json, TriggerDetail& triggerDetail);
}
