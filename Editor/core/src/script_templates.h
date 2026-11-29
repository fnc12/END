#pragma once

// The engine's script templates as data: for every condition and action type its internal name,
// the name WorldBuilder lists it under and the sentence it is shown as, with the types of its
// parameters (ScriptEngine::init()). The tables are generated from the engine's source
// (script_templates.inc, script_parameter_types.inc; `end-editor-cli --script-templates`) and a
// core test checks that they still match it. The core does not link the engine.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace end_editor {

    // Parameter::ParameterType: a parameter's type code in the file is its index.
    enum class ScriptParameterType : std::int32_t {
#define END_EDITOR_PARAMETER_TYPE(name) name,
#include "script_parameter_types.inc"
#undef END_EDITOR_PARAMETER_TYPE
    };

    // MAX_PARMS of Scripts.h: a template has at most this many parameters and sentence parts.
    constexpr std::size_t scriptMaxParameters = 12;

    // A condition's or an action's Template, as ScriptEngine::init() sets it up.
    struct ScriptTemplate {
        std::string_view internalName;  // what the file stores as the type's name ("TEAM_DESTROYED")
        std::string_view uiName;  // the code's m_uiName ("Team_/ Team has been destroyed.")
        std::int32_t parameterCount = 0;
        std::array<ScriptParameterType, scriptMaxParameters> parameters{};
        std::int32_t uiStringCount = 0;
        // The sentence: uiStrings[i], then parameter i, for i = 0..11 (Condition::getUiText()).
        std::array<std::string_view, scriptMaxParameters> uiStrings{};
    };

    enum class ScriptLineKind { condition, action };

    // Every template of a kind, indexed by its type code (Condition::ConditionType,
    // ScriptAction::ScriptActionType).
    std::span<const ScriptTemplate> scriptTemplates(ScriptLineKind kind);
    // The type code whose template has this internal name.
    std::optional<std::int32_t> findScriptTemplate(ScriptLineKind kind, std::string_view internalName);
    // "WAYPOINT"; "" for a code that is not one of the enum's.
    std::string_view scriptParameterTypeName(std::int32_t code);
    std::size_t scriptParameterTypeCount();
}
