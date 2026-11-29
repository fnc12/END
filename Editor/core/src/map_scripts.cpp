#include "map_scripts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

// Chunk versions of Scripts.cpp (K_SCRIPT_*_VERSION_*).

namespace end_editor {

    namespace {
        constexpr std::uint16_t scriptVersionWithDelay = 2;  // K_SCRIPT_DATA_VERSION_2
        constexpr std::uint16_t groupVersionWithSubroutine = 2;  // K_SCRIPT_GROUP_DATA_VERSION_2
        constexpr std::uint16_t conditionVersionWithName = 4;  // K_SCRIPT_CONDITION_VERSION_4
        constexpr std::uint16_t actionVersionWithName = 2;  // K_SCRIPT_ACTION_VERSION_2

        UnknownScriptChunk unknownChunk(const DataChunkReader::Chunk& chunk) {
            return UnknownScriptChunk{chunk.name, chunk.version, chunk.end - chunk.start};
        }

        // Runs `read` for the open chunk; a damaged chunk becomes `problem`, its parents go on.
        template<class F>
        void guarded(DataChunkReader& file, std::string& problem, F&& read) {
            const auto depth = file.depth();
            try {
                read();
            } catch (const ChunkError& error) {
                if (!problem.empty()) {
                    problem += "; ";
                }
                problem += error.what();
                file.closeChunksTo(depth);
            }
        }

        ScriptParameter readParameter(DataChunkReader& file) {
            ScriptParameter parameter;
            parameter.type = file.readInt();
            if (parameter.type == std::int32_t(ScriptParameterType::COORD3D)) {
                ScriptParameter::Coord coord;
                for (auto& value: coord.xyz) {
                    value = file.readReal();
                }
                parameter.value = coord;
            } else {
                ScriptParameter::Plain plain;
                plain.integer = file.readInt();
                plain.real = file.readReal();
                plain.text = file.readAsciiString();
                parameter.value = std::move(plain);
            }
            return parameter;
        }

        ScriptParameter plainParameter(ScriptParameterType type, std::int32_t integer = 0, std::string text = {}) {
            ScriptParameter parameter;
            parameter.type = std::int32_t(type);
            parameter.value = ScriptParameter::Plain{integer, 0, std::move(text)};
            return parameter;
        }

        void note(std::string& repair, const std::string& text) {
            repair += (repair.empty() ? "" : " ") + text;
        }

        // Parameter::ReadParameter's renames of old names.
        void renameOnRead(ScriptLine& line) {
            for (auto& parameter: line.parameters) {
                auto* plain = std::get_if<ScriptParameter::Plain>(&parameter.value);
                if (!plain) {
                    continue;
                }
                const auto old = plain->text;
                if (parameter.type == std::int32_t(ScriptParameterType::OBJECT_TYPE) &&
                    old.rfind("Fundamentalist", 0) == 0) {
                    plain->text = "GLA" + old.substr(14);
                } else if (parameter.type == std::int32_t(ScriptParameterType::UPGRADE) &&
                           (old == "Upgrade_AmericaRangerCaptureBuilding" ||
                            old == "Upgrade_ChinaRedguardCaptureBuilding" ||
                            old == "Upgrade_GLARebelCaptureBuilding")) {
                    plain->text = "Upgrade_InfantryCaptureBuilding";
                }
                if (plain->text != old) {
                    note(line.repair, "The file says '" + old + "': the game reads it as '" + plain->text + "'.");
                }
            }
        }

        // The "heal old files" parts of Condition::ParseConditionDataChunk and ScriptAction::ParseAction
        // (Scripts.cpp), by the template's internal name. Ported by hand: keep them in step.
        void repairOldForm(ScriptLine& line, ScriptLineKind kind) {
            using T = ScriptParameterType;
            const auto templates = scriptTemplates(kind);
            if (line.templateIndex < 0) {
                return;
            }
            const auto name = templates[std::size_t(line.templateIndex)].internalName;
            auto& p = line.parameters;
            const auto count = p.size();
            const auto added = [&](const std::string& what) {
                note(line.repair,
                     "The file stores " + std::to_string(count) + " parameters, an older form: the game adds " + what +
                         " when it reads it.");
            };
            if (kind == ScriptLineKind::condition) {
                static constexpr std::string_view surfaces[] = {"TEAM_INSIDE_AREA_PARTIALLY",
                                                                "TEAM_INSIDE_AREA_ENTIRELY",
                                                                "TEAM_OUTSIDE_AREA_ENTIRELY",
                                                                "TEAM_ENTERED_AREA_PARTIALLY",
                                                                "TEAM_ENTERED_AREA_ENTIRELY",
                                                                "TEAM_EXITED_AREA_ENTIRELY",
                                                                "TEAM_EXITED_AREA_PARTIALLY"};
                if (line.version < 2 &&
                    std::find(std::begin(surfaces), std::end(surfaces), name) != std::end(surfaces)) {
                    // The engine sets parameter [count] and then says it has 3.
                    p.resize(std::max<std::size_t>(count, 2));
                    p.resize(3);
                    p[2] = plainParameter(T::SURFACES_ALLOWED, 3);
                    added("Surfaces Allowed: Ground or Air");
                } else if (name == "SKIRMISH_SPECIAL_POWER_READY" && count == 1) {
                    p.insert(p.begin(), plainParameter(T::SIDE, 0, "<This Player>"));
                    added("Player '<This Player>' first");
                }
                return;
            }
            if (name == "SKIRMISH_FIRE_SPECIAL_POWER_AT_MOST_COST" && count == 1) {
                p.insert(p.begin(), plainParameter(T::SIDE, 0, "<This Player>"));
                added("Player '<This Player>' first");
            } else if (name == "TEAM_FOLLOW_WAYPOINTS" && count == 2) {
                p.push_back(plainParameter(T::BOOLEAN, 1));
                added("TRUE");
            } else if (name == "SKIRMISH_BUILD_BASE_DEFENSE_FRONT" && count == 1) {
                const auto* plain = std::get_if<ScriptParameter::Plain>(&p[0].value);
                const bool flank = plain && plain->integer != 0;
                p.clear();
                if (flank) {
                    if (const auto type = findScriptTemplate(kind, "SKIRMISH_BUILD_BASE_DEFENSE_FLANK")) {
                        line.templateIndex = *type;
                    }
                }
                note(line.repair,
                     std::string("The file stores 1 parameter, an older form: the game reads it as ") +
                         (flank ? "the flank's defense" : "the front's defense") + " without parameters.");
            } else if ((name == "NAMED_SET_ATTITUDE" || name == "TEAM_SET_ATTITUDE") && count >= 2 &&
                       p[1].type == std::int32_t(T::INT)) {
                p[1].type = std::int32_t(T::AI_MOOD);
                note(line.repair, "The file stores the attitude as a number: the game reads it as an AI mood.");
            } else if ((name == "MAP_REVEAL_AT_WAYPOINT" || name == "MAP_SHROUD_AT_WAYPOINT") && count == 2) {
                p.push_back(plainParameter(T::SIDE));
                added("an empty player");
            } else if ((name == "MAP_REVEAL_ALL" || name == "MAP_REVEAL_ALL_PERM" ||
                        name == "MAP_REVEAL_ALL_UNDO_PERM" || name == "MAP_SHROUD_ALL") &&
                       count == 0) {
                p.push_back(plainParameter(T::SIDE));
                added("an empty player");
            } else if (name == "SPEECH_PLAY" && count == 1) {
                p.push_back(plainParameter(T::BOOLEAN, 1));
                added("TRUE");
            } else if ((name == "CAMERA_MOD_SET_FINAL_ZOOM" || name == "CAMERA_MOD_SET_FINAL_PITCH") && count == 1) {
                p.push_back(plainParameter(T::PERCENT));
                p.push_back(plainParameter(T::PERCENT));
                added("ease-in and ease-out 0%");
            } else if ((name == "MOVE_CAMERA_TO" || name == "MOVE_CAMERA_ALONG_WAYPOINT_PATH" ||
                        name == "CAMERA_LOOK_TOWARD_OBJECT") &&
                       count == 3) {
                p.push_back(plainParameter(T::REAL));
                p.push_back(plainParameter(T::REAL));
                added("ease-in and ease-out 0");
            } else if ((name == "RESET_CAMERA" || name == "ZOOM_CAMERA" || name == "PITCH_CAMERA" ||
                        name == "ROTATE_CAMERA") &&
                       count == 2) {
                p.push_back(plainParameter(T::REAL));
                p.push_back(plainParameter(T::REAL));
                added("ease-in and ease-out 0");
            } else if (name == "CAMERA_LOOK_TOWARD_WAYPOINT" && (count == 2 || count == 4)) {
                if (count == 2) {
                    p.push_back(plainParameter(T::REAL));
                    p.push_back(plainParameter(T::REAL));
                }
                p.push_back(plainParameter(T::BOOLEAN, 0));
                added(count == 2 ? "ease-in and ease-out 0 and FALSE" : "FALSE");
            }
        }

        // Condition and ScriptAction: a type, its name (from the chunk's version on), the parameters.
        ScriptLine readLine(DataChunkReader& file, const DataChunkReader::Chunk& chunk, ScriptLineKind kind) {
            ScriptLine line;
            line.version = chunk.version;
            guarded(file, line.problem, [&] {
                line.type = file.readInt();
                const auto nameVersion =
                    kind == ScriptLineKind::condition ? conditionVersionWithName : actionVersionWithName;
                if (chunk.version >= nameVersion) {
                    // DataChunkInput::readNameKey: an id of the table of contents, shifted by 8.
                    const auto keyAndType = std::uint32_t(file.readInt());
                    line.storedName = file.nameOf(keyAndType >> 8);
                    line.hasStoredName = true;
                }
                const auto count = file.readInt();
                if (count < 0 || std::size_t(count) > scriptMaxParameters) {
                    throw ChunkError(std::to_string(count) + " parameters (at most 12)");
                }
                for (std::int32_t i = 0; i < count; ++i) {
                    line.parameters.push_back(readParameter(file));
                }
                if (!file.atEndOfChunk()) {
                    throw ChunkError(std::to_string(file.left()) + " bytes not read");
                }
            });

            // Which template the engine uses for it.
            const auto templates = scriptTemplates(kind);
            const bool inRange = line.type >= 0 && std::size_t(line.type) < templates.size();
            if (!line.hasStoredName) {
                line.templateIndex = inRange ? line.type : -1;
            } else if (inRange && templates[std::size_t(line.type)].internalName == line.storedName) {
                line.templateIndex = line.type;
            } else if (const auto byName = findScriptTemplate(kind, line.storedName)) {
                line.templateIndex = *byName;
                line.status = ScriptLineStatus::matchedByName;
            }
            line.storedParameterCount = line.parameters.size();
            renameOnRead(line);
            repairOldForm(line, kind);
            if (line.templateIndex < 0) {
                line.status = ScriptLineStatus::unknown;
            } else if (templates[std::size_t(line.templateIndex)].parameterCount !=
                       std::int32_t(line.parameters.size())) {
                line.status = ScriptLineStatus::parameterCount;
            } else if (line.status != ScriptLineStatus::matchedByName) {
                line.status = ScriptLineStatus::known;
            }
            return line;
        }

        Script readScript(DataChunkReader& file, const DataChunkReader::Chunk& chunk) {
            Script script;
            script.version = chunk.version;
            guarded(file, script.problem, [&] {
                script.name = file.readAsciiString();
                script.comment = file.readAsciiString();
                script.conditionComment = file.readAsciiString();
                script.actionComment = file.readAsciiString();
                script.active = file.readByte() != 0;
                script.oneShot = file.readByte() != 0;
                script.easy = file.readByte() != 0;
                script.normal = file.readByte() != 0;
                script.hard = file.readByte() != 0;
                script.subroutine = file.readByte() != 0;
                if (chunk.version >= scriptVersionWithDelay) {
                    script.delaySeconds = file.readInt();
                }
                DataChunkReader::Chunk child;
                while (file.openChunk(child)) {
                    if (child.name == "OrCondition") {
                        auto& clause = script.conditions.emplace_back();
                        guarded(file, script.problem, [&] {
                            DataChunkReader::Chunk condition;
                            while (file.openChunk(condition)) {
                                if (condition.name == "Condition") {
                                    clause.conditions.push_back(readLine(file, condition, ScriptLineKind::condition));
                                } else {
                                    clause.unknown.push_back(unknownChunk(condition));
                                }
                                file.closeChunk();
                            }
                        });
                    } else if (child.name == "ScriptAction") {
                        script.actions.push_back(readLine(file, child, ScriptLineKind::action));
                    } else if (child.name == "ScriptActionFalse") {
                        script.falseActions.push_back(readLine(file, child, ScriptLineKind::action));
                    } else {
                        script.unknown.push_back(unknownChunk(child));
                    }
                    file.closeChunk();
                }
            });
            return script;
        }

        ScriptGroup readGroup(DataChunkReader& file, const DataChunkReader::Chunk& chunk) {
            ScriptGroup group;
            group.version = chunk.version;
            guarded(file, group.problem, [&] {
                group.name = file.readAsciiString();
                group.active = file.readByte() != 0;
                if (chunk.version >= groupVersionWithSubroutine) {
                    group.subroutine = file.readByte() != 0;
                }
                DataChunkReader::Chunk child;
                while (file.openChunk(child)) {
                    if (child.name == "Script") {
                        group.scripts.push_back(readScript(file, child));
                    } else {
                        group.unknown.push_back(unknownChunk(child));
                    }
                    file.closeChunk();
                }
            });
            return group;
        }

        std::string fixed(float value, int decimals) {
            char text[64];
            std::snprintf(text, sizeof(text), "%.*f", decimals, double(value));
            return text;
        }

        constexpr float pi = 3.14159265358979323846f;
    }

    const ScriptTemplate* ScriptLine::scriptTemplate(ScriptLineKind kind) const {
        const auto templates = scriptTemplates(kind);
        if (this->templateIndex < 0 || std::size_t(this->templateIndex) >= templates.size()) {
            return nullptr;
        }
        return &templates[std::size_t(this->templateIndex)];
    }

    void parseMapScripts(DataChunkReader& file, const DataChunkReader::Chunk& chunk, MapScripts& scripts) {
        scripts.present = true;
        scripts.version = chunk.version;
        std::string problem;
        guarded(file, problem, [&] {
            DataChunkReader::Chunk child;
            while (file.openChunk(child)) {
                if (child.name == "ScriptList") {
                    auto& list = scripts.lists.emplace_back();
                    guarded(file, list.problem, [&] {
                        DataChunkReader::Chunk entry;
                        while (file.openChunk(entry)) {
                            if (entry.name == "Script") {
                                list.entries.emplace_back(readScript(file, entry));
                            } else if (entry.name == "ScriptGroup") {
                                list.entries.emplace_back(readGroup(file, entry));
                            } else {
                                list.entries.emplace_back(unknownChunk(entry));
                            }
                            file.closeChunk();
                        }
                    });
                } else {
                    scripts.unknown.push_back(unknownChunk(child));
                }
                file.closeChunk();
            }
            if (!file.atEndOfChunk()) {
                throw ChunkError(std::to_string(file.left()) + " bytes that are no chunk");
            }
        });
        if (!problem.empty()) {
            scripts.problems.push_back("PlayerScriptsList: " + problem);
        }
    }

    std::string scriptParameterText(const ScriptParameter& parameter) {
        using T = ScriptParameterType;
        if (const auto* coord = std::get_if<ScriptParameter::Coord>(&parameter.value)) {
            return "(" + fixed(coord->xyz[0], 2) + "," + fixed(coord->xyz[1], 2) + "," + fixed(coord->xyz[2], 2) + ")";
        }
        const auto& plain = std::get<ScriptParameter::Plain>(parameter.value);
        const std::string text = plain.text.empty() ? std::string("???") : scriptTextToUtf8(plain.text);
        const auto quotedAs = [&](const char* prefix) {
            return std::string(prefix) + "'" + text + "'";
        };
        if (parameter.type < 0 || std::size_t(parameter.type) >= scriptParameterTypeCount()) {
            return "[parameter type " + std::to_string(parameter.type) + ": " + std::to_string(plain.integer) + ", " +
                   fixed(plain.real, 2) + ", '" + scriptTextToUtf8(plain.text) + "']";
        }
        switch (T(parameter.type)) {
            case T::SOUND:
                return quotedAs("Sound ");
            case T::SCRIPT:
                return quotedAs("Script ");
            case T::TEAM_STATE:
            case T::OBJECT_TYPE:
            case T::COUNTER:
            case T::DIALOG:
            case T::SKIRMISH_WAYPOINT_PATH:
            case T::MUSIC:
            case T::MOVIE:
            case T::OBJECT_TYPE_LIST:
                return quotedAs("");
            case T::SCRIPT_SUBROUTINE:
                return quotedAs("Subroutine ");
            case T::ATTACK_PRIORITY_SET:
                return quotedAs("Attack priority set ");
            case T::WAYPOINT:
                return quotedAs("Waypoint ");
            case T::WAYPOINT_PATH:
                return quotedAs("Waypoint Path ");
            case T::TRIGGER_AREA:
                return quotedAs(" area ");
            case T::COMMAND_BUTTON:
                return quotedAs("Command button: ");
            case T::FONT_NAME:
                return quotedAs("Font: ");
            case T::LOCALIZED_TEXT:
                return quotedAs("Localized String: ");
            case T::TEXT_STRING:
                return quotedAs("String: ");
            case T::TEAM:
                return quotedAs("Team ");
            case T::UNIT:
                return quotedAs("Unit ");
            case T::BRIDGE:
                return quotedAs("Bridge ");
            case T::ANGLE:
                return fixed(plain.real * 180 / pi, 2) + " degrees";
            case T::PERCENT:
                return fixed(plain.real * 100.0f, 2) + "%";
            case T::KIND_OF_PARAM:
                // The file stores the KindOf name (Parameter::WriteParameter); the engine turns it
                // into its bit when it reads it.
                return plain.text.empty() ? "Kind is ???" : "Kind is '" + text + "'";
            case T::SIDE:
                return quotedAs("Player ");
            case T::INT:
                return " " + std::to_string(plain.integer) + " ";
            case T::BOOLEAN:
                return plain.integer ? "TRUE" : "FALSE";
            case T::REAL:
                return fixed(plain.real, 2);
            case T::FLAG:
                return quotedAs("Flag named ");
            case T::COMPARISON: {
                static constexpr const char* names[] = {"Less Than",
                                                        "Less Than or Equal",
                                                        "Equal To",
                                                        "Greater Than or Equal To",
                                                        "Greater Than",
                                                        "Not Equal To"};
                if (plain.integer >= 0 && plain.integer < 6) {
                    return names[plain.integer];
                }
                break;
            }
            case T::RELATION:  // Relationship of GameCommon.h
                switch (plain.integer) {
                    case 0:
                        return "Enemy";
                    case 1:
                        return "Neutral";
                    case 2:
                        return "Friend";
                }
                break;
            case T::AI_MOOD:  // AttitudeType of AI.h
                switch (plain.integer) {
                    case -2:
                        return "Sleep";
                    case -1:
                        return "Passive";
                    case 0:
                        return "Normal";
                    case 1:
                        return "Alert";
                    case 2:
                        return "Aggressive";
                }
                break;
            case T::RADAR_EVENT_TYPE:  // RadarEventType of Radar.h
                switch (plain.integer) {
                    case 0:  // RADAR_EVENT_INVALID: the engine shows it as a construction
                    case 1:
                        return "Construction";
                    case 2:
                        return "Upgrade";
                    case 3:
                        return "Under Attack";
                    case 4:
                        return "Information";
                    case 6:
                        return "Infiltration";
                }
                break;
            case T::LEFT_OR_RIGHT:  // EvacDisposition of ContainModule.h
                switch (plain.integer) {
                    case 3:
                        return "normal (burst from center)";
                    case 1:
                        return "left";
                    case 2:
                        return "right";
                    default:
                        return "unspecified";
                }
            case T::COLOR:
                return " R:" + std::to_string((plain.integer & 0x00ff0000) >> 16) +
                       " G:" + std::to_string((plain.integer & 0x0000ff00) >> 8) +
                       " B:" + std::to_string(plain.integer & 0x000000ff) + " ";
            case T::SPECIAL_POWER:
                return quotedAs("Special power ");
            case T::SCIENCE:
                return quotedAs("Science ");
            case T::SCIENCE_AVAILABILITY:
                return quotedAs("Science availability ");
            case T::UPGRADE:
                return quotedAs("Upgrade ");
            case T::COMMANDBUTTON_ABILITY:
            case T::COMMANDBUTTON_ALL_ABILITIES:
                return quotedAs("Ability ");
            case T::EMOTICON:
                return quotedAs("Emoticon ");
            case T::BOUNDARY: {  // BORDER_COLORS of BorderColors.h
                static constexpr const char* colors[] =
                    {"Orange", "Green", "Blue", "Cyan", "Magenta", "Yellow", "Purple", "Pink"};
                const auto index = ((plain.integer % 8) + 8) % 8;
                return std::string("Boundary ") + colors[index];
            }
            case T::BUILDABLE: {  // BuildableStatusNames of ThingTemplate.h
                static constexpr const char* names[] = {"Yes", "Ignore_Prerequisites", "No", "Only_By_AI"};
                if (plain.integer >= 0 && plain.integer < 4) {
                    return std::string("Buildable (") + names[plain.integer] + ")";
                }
                return "Buildable ???";
            }
            case T::SURFACES_ALLOWED: {  // Surfaces of Scripts.cpp
                static constexpr const char* names[] = {"Ground", "Air", "Ground or Air"};
                if (plain.integer > 0 && plain.integer <= 3) {
                    return std::string("Surfaces Allowed: ") + names[plain.integer - 1];
                }
                return "Surfaces Allowed: ???";
            }
            case T::SHAKE_INTENSITY: {  // ShakeIntensities of Scripts.cpp
                static constexpr const char* names[] =
                    {"Subtle", "Normal", "Strong", "Severe", "Cine_Extreme", "Cine_Insane"};
                if (plain.integer > 0 && plain.integer < 6) {
                    return std::string("Shake Intensity: ") + names[plain.integer];
                }
                return "Shake Intensity: ???";
            }
            case T::OBJECT_STATUS:
                return plain.text.empty() ? "Object Status is ???" : "Object Status is '" + text + "'";
            case T::FACTION_NAME:
                return "Faction Name: " + text;
            case T::REVEALNAME:
                return "Reveal Name: " + text;
            case T::OBJECT_PANEL_FLAG:
                return "Object Flag: " + text;
            case T::COORD3D:  // stored as x, y, z (above)
                break;
        }
        // A value the engine's text has no word for: what is stored.
        return "[" + std::string(scriptParameterTypeName(parameter.type)) + " " + std::to_string(plain.integer) + "]";
    }

    std::string scriptLineText(const ScriptLine& line, ScriptLineKind kind) {
        std::string text;
        forEachScriptTextPart(line, kind, [&](std::string_view part, const ScriptParameter*) {
            text += part;
        });
        return text;
    }

    std::string scriptTextToUtf8(std::string_view text) {
        std::string result;
        result.reserve(text.size());
        for (const char c: text) {
            const auto byte = static_cast<unsigned char>(c);
            if (byte < 0x80) {
                result.push_back(c);
            } else {
                result.push_back(char(0xC0 | (byte >> 6)));
                result.push_back(char(0x80 | (byte & 0x3F)));
            }
        }
        return result;
    }
}
