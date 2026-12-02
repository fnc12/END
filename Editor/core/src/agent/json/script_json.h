#pragma once

#include "agent/json/json.h"
#include "agent/model/group_members.h"
#include "agent/model/script_detail.h"
#include "agent/model/script_entry.h"
#include "agent/model/script_group.h"
#include "agent/model/script_hint.h"
#include "agent/model/script_line.h"
#include "agent/model/script_part.h"
#include "agent/model/script_player.h"
#include "agent/model/script_reference.h"
#include "agent/model/script_sections.h"
#include "agent/model/script_summary.h"
#include "agent/model/script_tree.h"

// The open map's scripts: GET /map/scripts (the tree) and /map/scripts/<id> (one with its lines).
namespace end_editor::agent {

    void to_json(Json& json, const ScriptHint& scriptHint);

    void from_json(const Json& json, ScriptHint& scriptHint);

    void to_json(Json& json, const ScriptSummary& scriptSummary);

    void from_json(const Json& json, ScriptSummary& scriptSummary);

    // id, kind, name, label, active, subroutine, a script's summary, problems.
    void to_json(Json& json, const ScriptEntry& scriptEntry);

    void from_json(const Json& json, ScriptEntry& scriptEntry);

    // The group's entry, then "scripts".
    void to_json(Json& json, const ScriptGroup& scriptGroup);

    void from_json(const Json& json, ScriptGroup& scriptGroup);

    // Its fields, then "items": scripts, and groups (with "scripts").
    void to_json(Json& json, const ScriptPlayer& scriptPlayer);

    void from_json(const Json& json, ScriptPlayer& scriptPlayer);

    void to_json(Json& json, const ScriptTree& scriptTree);

    void from_json(const Json& json, ScriptTree& scriptTree);

    // "parameter_type" and "raw" only for a value.
    void to_json(Json& json, const ScriptPart& scriptPart);

    void from_json(const Json& json, ScriptPart& scriptPart);

    void to_json(Json& json, const ScriptLine& scriptLine);

    void from_json(const Json& json, ScriptLine& scriptLine);

    // "if" (a list of OR blocks, each a list of conditions), "then", "else".
    void to_json(Json& json, const ScriptSections& scriptSections);

    void from_json(const Json& json, ScriptSections& scriptSections);

    void to_json(Json& json, const ScriptReference& scriptReference);

    void from_json(const Json& json, ScriptReference& scriptReference);

    // "scripts".
    void to_json(Json& json, const GroupMembers& groupMembers);

    void from_json(const Json& json, GroupMembers& groupMembers);

    // Its fields and hints, then a script's sections or a group's scripts.
    void to_json(Json& json, const ScriptDetail& scriptDetail);

    void from_json(const Json& json, ScriptDetail& scriptDetail);
}
