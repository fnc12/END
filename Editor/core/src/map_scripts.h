#pragma once

// A map's scripts as the file stores them: the PlayerScriptsList chunk inside SidesList, one
// ScriptList per player of the SidesList (in its order), each with its scripts and script groups
// (a group holds scripts), a script with its OR clauses of AND-ed conditions, its actions and its
// false actions, each condition and action a type and typed parameters. The readers follow the
// engine's (Scripts.cpp: ScriptList::ParseScriptsDataChunk and what it registers); the editor
// only reads them, the file keeps every byte (map_document.h copies SidesList as it is).

#include "data_chunk.h"
#include "script_templates.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace end_editor {

    // A chunk where the engine registers no reader for it: kept as what it is, never dropped.
    struct UnknownScriptChunk {
        std::string name;
        std::uint16_t version = 0;
        std::size_t bytes = 0;
    };

    // Parameter::ReadParameter: a type code, then x, y, z for COORD3D, else an int, a real and a
    // string (the engine reads the same three for every other type and uses what the type needs).
    struct ScriptParameter {
        struct Plain {
            std::int32_t integer = 0;
            float real = 0;
            std::string text;
        };
        struct Coord {
            std::array<float, 3> xyz{};
        };
        std::int32_t type = 0;  // Parameter::ParameterType as stored (may be one the editor does not know)
        std::variant<Plain, Coord> value;
    };

    // How a condition or an action stands against the engine's templates (Condition::
    // ParseConditionDataChunk, ScriptAction::ParseAction).
    enum class ScriptLineStatus {
        known,  // the template of its type code (and of its stored name)
        // Its stored name is another type's: the engine uses that one, like here ("Rematching").
        matchedByName,
        // No template: its type code is out of range and it stores no name, or its name is none of
        // them. The engine reads such a condition as False and such an action as a no-op.
        unknown,
        // A template, but another number of parameters than it has (after the engine's repairs of
        // older forms): the engine reads such a condition as False and such an action as a no-op.
        parameterCount,
    };

    // A Condition or a ScriptAction (true or false).
    struct ScriptLine {
        std::uint16_t version = 0;
        std::int32_t type = 0;  // the type code as stored
        // The type's internal name the file stores with it (Condition version 4, ScriptAction
        // version 2 and later), "" when it stores none.
        std::string storedName;
        bool hasStoredName = false;
        // The parameters as the engine has them once it has read the line: what the file stores,
        // repaired the way Condition::ParseConditionDataChunk and ScriptAction::ParseAction repair
        // older forms (parameters added with their defaults, an old type replaced) and with the
        // names ReadParameter renames. `repair` says what was changed, "" nothing.
        std::vector<ScriptParameter> parameters;
        std::size_t storedParameterCount = 0;
        std::string repair;
        std::string problem;  // what could not be read (the line is shown as far as it was)

        // Resolved once when read.
        ScriptLineStatus status = ScriptLineStatus::unknown;
        std::int32_t templateIndex = -1;  // the template used, -1 none

        const ScriptTemplate* scriptTemplate(ScriptLineKind kind) const;
    };

    struct ScriptOrClause {
        std::vector<ScriptLine> conditions;  // AND-ed
        std::vector<UnknownScriptChunk> unknown;
    };

    struct Script {
        std::uint16_t version = 0;
        std::string name;
        std::string comment;
        std::string conditionComment;
        std::string actionComment;
        bool active = true;
        bool oneShot = false;  // "Deactivate upon success"
        bool easy = true, normal = true, hard = true;
        bool subroutine = false;
        std::int32_t delaySeconds = 0;  // Script version 2: evaluate every N seconds (0 every frame)
        std::vector<ScriptOrClause> conditions;  // OR-ed
        std::vector<ScriptLine> actions;  // "ScriptAction": when the conditions are true
        std::vector<ScriptLine> falseActions;  // "ScriptActionFalse": when they are false
        std::vector<UnknownScriptChunk> unknown;
        std::string problem;
    };

    struct ScriptGroup {
        std::uint16_t version = 0;
        std::string name;
        bool active = true;
        bool subroutine = false;  // ScriptGroup version 2
        std::vector<Script> scripts;
        std::vector<UnknownScriptChunk> unknown;
        std::string problem;
    };

    // A player's ScriptList: scripts and groups in file order (the engine writes the scripts first).
    using ScriptListEntry = std::variant<Script, ScriptGroup, UnknownScriptChunk>;
    struct ScriptList {
        std::vector<ScriptListEntry> entries;
        std::string problem;
    };

    struct MapScripts {
        bool present = false;  // the SidesList has a PlayerScriptsList
        std::uint16_t version = 0;
        std::vector<ScriptList> lists;  // list i belongs to the SidesList's player i
        std::vector<UnknownScriptChunk> unknown;
        std::vector<std::string> problems;  // what could not be read, chunk by chunk
    };

    // Reads a PlayerScriptsList chunk (open in `file`). Damaged parts become problems of the
    // part they are in; the rest is read.
    void parseMapScripts(DataChunkReader& file, const DataChunkReader::Chunk& chunk, MapScripts& scripts);

    // Parameter::getUiText(): how WorldBuilder shows a parameter in a sentence ("Team 'teamA'",
    // " 5 ", "Greater Than"). A type the editor does not know is shown with every stored value.
    std::string scriptParameterText(const ScriptParameter& parameter);

    // A condition's or an action's sentence (Condition::getUiText(), ScriptAction::getUiText()):
    // the template's ui string i, then parameter i, for i = 0..11, as parts: `parameter` is the
    // parameter a part shows, nullptr for the template's text. A line without a template is shown
    // as what it stores: its type and name, then each parameter.
    template<class F>
    void forEachScriptTextPart(const ScriptLine& line, ScriptLineKind kind, F&& part);
    std::string scriptLineText(const ScriptLine& line, ScriptLineKind kind);

    // The engine's AsciiString is bytes (Windows' Latin-1 code page): as UTF-8 for display.
    std::string scriptTextToUtf8(std::string_view text);

    // Implementation.
    template<class F>
    void forEachScriptTextPart(const ScriptLine& line, ScriptLineKind kind, F&& part) {
        if (const auto* t = line.scriptTemplate(kind)) {
            for (std::size_t i = 0; i < scriptMaxParameters; ++i) {
                if (std::int32_t(i) < t->uiStringCount && !t->uiStrings[i].empty()) {
                    part(t->uiStrings[i], static_cast<const ScriptParameter*>(nullptr));
                }
                if (i < line.parameters.size()) {
                    const auto text = scriptParameterText(line.parameters[i]);
                    part(std::string_view(text), &line.parameters[i]);
                }
            }
            return;
        }
        std::string head = kind == ScriptLineKind::condition ? "Unknown condition " : "Unknown action ";
        head += std::to_string(line.type);
        if (line.hasStoredName) {
            head += " \"" + line.storedName + "\"";
        }
        head += line.parameters.empty() ? "" : ": ";
        part(std::string_view(head), static_cast<const ScriptParameter*>(nullptr));
        for (std::size_t i = 0; i < line.parameters.size(); ++i) {
            if (i > 0) {
                part(std::string_view(", "), static_cast<const ScriptParameter*>(nullptr));
            }
            const auto text = scriptParameterText(line.parameters[i]);
            part(std::string_view(text), &line.parameters[i]);
        }
    }
}
