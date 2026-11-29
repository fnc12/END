#pragma once

// Reads the script templates from the engine's own source, the way ScriptEngine::init() builds
// them: the enums of Scripts.h (Condition::ConditionType, ScriptAction::ScriptActionType,
// Parameter::ParameterType) and every `curTemplate->m_... = ...;` statement of ScriptEngine.cpp.
// The core does not link the engine: it keeps these templates as data (src/script_templates.inc,
// src/script_parameter_types.inc), which `end-editor-cli --script-templates <repository>` writes
// from this reader and a core test compares with what the engine's files say now, so they cannot
// drift apart. Not part of the core library: only the CLI and the tests use it.

#include <filesystem>
#include <string>
#include <vector>

namespace end_editor_tools {

    // One template as ScriptEngine::init() leaves it (before the "[n]" it appends to m_uiName).
    // Fields not assigned keep Template::Template()'s values.
    struct SourceTemplate {
        std::string internalName;
        std::string uiName = "UNUSED/(placeholder)/placeholder";
        int numParameters = 0;
        std::vector<std::string> parameters = std::vector<std::string>(12);  // ParameterType names
        int numUiStrings = 0;
        std::vector<std::string> uiStrings = std::vector<std::string>(12);
    };

    struct SourceTemplates {
        std::vector<std::string> parameterTypes;  // Parameter::ParameterType, in order
        std::vector<std::string> conditionTypes;  // Condition::ConditionType
        std::vector<std::string> actionTypes;  // ScriptAction::ScriptActionType
        std::vector<SourceTemplate> conditions;  // indexed like conditionTypes
        std::vector<SourceTemplate> actions;
    };

    // The engine's files, relative to the repository.
    inline const char* const scriptsHeaderPath = "GeneralsMD/Code/GameEngine/Include/GameLogic/Scripts.h";
    inline const char* const scriptEnginePath =
        "GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/ScriptEngine.cpp";

    // Reads both files of `repository`. False with `error` when a file is missing or a statement
    // that sets a template has a form the reader does not know.
    bool
    readScriptTemplateSources(const std::filesystem::path& repository, SourceTemplates& result, std::string& error);

    // The text of src/script_parameter_types.inc and src/script_templates.inc.
    std::string renderParameterTypes(const SourceTemplates& templates);
    std::string renderTemplates(const SourceTemplates& templates);
}
