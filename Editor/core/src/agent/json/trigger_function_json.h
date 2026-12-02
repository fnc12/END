#pragma once

#include "agent/json/json.h"
#include "agent/model/trigger_function.h"

// GET /triggers/functions: the trigger function table.
namespace end_editor::agent {

    // "parameters" is the list of its parameter types.
    void to_json(Json& json, const TriggerFunction& triggerFunction);

    void from_json(const Json& json, TriggerFunction& triggerFunction);
}
