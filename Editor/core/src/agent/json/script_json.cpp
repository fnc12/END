#include "agent/json/script_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const ScriptHint& scriptHint) {
        json = Json::object();
        json["topic"] = scriptHint.topic;
        json["text"] = scriptHint.text;
        json["source"] = scriptHint.source;
    }

    void from_json(const Json& json, ScriptHint& scriptHint) {
        json.at("topic").get_to(scriptHint.topic);
        json.at("text").get_to(scriptHint.text);
        json.at("source").get_to(scriptHint.source);
    }

    void to_json(Json& json, const ScriptSummary& scriptSummary) {
        json = Json::object();
        json["one_shot"] = scriptSummary.oneShot;
        json["easy"] = scriptSummary.easy;
        json["normal"] = scriptSummary.normal;
        json["hard"] = scriptSummary.hard;
        json["delay_seconds"] = scriptSummary.delaySeconds;
        json["conditions"] = scriptSummary.conditions;
        json["or_blocks"] = scriptSummary.orBlocks;
        json["actions"] = scriptSummary.actions;
        json["false_actions"] = scriptSummary.falseActions;
    }

    void from_json(const Json& json, ScriptSummary& scriptSummary) {
        json.at("one_shot").get_to(scriptSummary.oneShot);
        json.at("easy").get_to(scriptSummary.easy);
        json.at("normal").get_to(scriptSummary.normal);
        json.at("hard").get_to(scriptSummary.hard);
        json.at("delay_seconds").get_to(scriptSummary.delaySeconds);
        json.at("conditions").get_to(scriptSummary.conditions);
        json.at("or_blocks").get_to(scriptSummary.orBlocks);
        json.at("actions").get_to(scriptSummary.actions);
        json.at("false_actions").get_to(scriptSummary.falseActions);
    }

    void to_json(Json& json, const ScriptEntry& scriptEntry) {
        json = Json::object();
        json["id"] = scriptEntry.id;
        json["kind"] = scriptEntry.kind;
        json["name"] = scriptEntry.name;
        json["label"] = scriptEntry.label;
        json["active"] = scriptEntry.active;
        json["subroutine"] = scriptEntry.subroutine;
        if (scriptEntry.scriptSummary) {
            json.update(Json(*scriptEntry.scriptSummary));
        }
        json["problems"] = scriptEntry.problems;
    }

    void from_json(const Json& json, ScriptEntry& scriptEntry) {
        json.at("id").get_to(scriptEntry.id);
        json.at("kind").get_to(scriptEntry.kind);
        json.at("name").get_to(scriptEntry.name);
        json.at("label").get_to(scriptEntry.label);
        json.at("active").get_to(scriptEntry.active);
        json.at("subroutine").get_to(scriptEntry.subroutine);
        scriptEntry.scriptSummary.reset();
        if (json.contains("one_shot")) {
            scriptEntry.scriptSummary = json.get<ScriptSummary>();
        }
        json.at("problems").get_to(scriptEntry.problems);
    }

    void to_json(Json& json, const ScriptGroup& scriptGroup) {
        json = scriptGroup.scriptEntry;
        json["scripts"] = scriptGroup.scriptEntries;
    }

    void from_json(const Json& json, ScriptGroup& scriptGroup) {
        json.get_to(scriptGroup.scriptEntry);
        json.at("scripts").get_to(scriptGroup.scriptEntries);
    }

    void to_json(Json& json, const ScriptPlayer& scriptPlayer) {
        json = Json::object();
        json["id"] = scriptPlayer.id;
        json["side"] = scriptPlayer.side;
        json["name"] = scriptPlayer.name;
        json["label"] = scriptPlayer.label;
        json["display_name"] = scriptPlayer.displayName;
        json["faction"] = scriptPlayer.faction;
        json["faction_side"] = scriptPlayer.factionSide;
        json["human"] = scriptPlayer.human;
        json["role"] = scriptPlayer.role;
        json["hint"] = scriptPlayer.hint;
        json["hint_source"] = scriptPlayer.hintSource;
        json["groups"] = scriptPlayer.groups;
        json["scripts"] = scriptPlayer.scripts;
        json["problems"] = scriptPlayer.problems;
        auto items = Json::array();
        for (const auto& scriptItem: scriptPlayer.scriptItems) {
            std::visit(
                [&items](const auto& entryOrGroup) {
                    items.push_back(entryOrGroup);
                },
                scriptItem);
        }
        json["items"] = std::move(items);
    }

    void from_json(const Json& json, ScriptPlayer& scriptPlayer) {
        json.at("id").get_to(scriptPlayer.id);
        json.at("side").get_to(scriptPlayer.side);
        json.at("name").get_to(scriptPlayer.name);
        json.at("label").get_to(scriptPlayer.label);
        json.at("display_name").get_to(scriptPlayer.displayName);
        json.at("faction").get_to(scriptPlayer.faction);
        json.at("faction_side").get_to(scriptPlayer.factionSide);
        json.at("human").get_to(scriptPlayer.human);
        json.at("role").get_to(scriptPlayer.role);
        json.at("hint").get_to(scriptPlayer.hint);
        json.at("hint_source").get_to(scriptPlayer.hintSource);
        json.at("groups").get_to(scriptPlayer.groups);
        json.at("scripts").get_to(scriptPlayer.scripts);
        json.at("problems").get_to(scriptPlayer.problems);
        scriptPlayer.scriptItems.clear();
        for (const auto& item: json.at("items")) {
            // A group is the item with its scripts.
            if (item.contains("scripts")) {
                scriptPlayer.scriptItems.emplace_back(item.get<ScriptGroup>());
            } else {
                scriptPlayer.scriptItems.emplace_back(item.get<ScriptEntry>());
            }
        }
    }

    void to_json(Json& json, const ScriptTree& scriptTree) {
        json = Json::object();
        json["hints"] = scriptTree.scriptHints;
        json["players"] = scriptTree.scriptPlayers;
    }

    void from_json(const Json& json, ScriptTree& scriptTree) {
        json.at("hints").get_to(scriptTree.scriptHints);
        json.at("players").get_to(scriptTree.scriptPlayers);
    }

    void to_json(Json& json, const ScriptPart& scriptPart) {
        json = Json::object();
        json["text"] = scriptPart.text;
        json["value"] = scriptPart.value;
        if (scriptPart.value) {
            json["parameter_type"] = scriptPart.parameterType;
            json["raw"] = scriptPart.raw;
        }
    }

    void from_json(const Json& json, ScriptPart& scriptPart) {
        json.at("text").get_to(scriptPart.text);
        json.at("value").get_to(scriptPart.value);
        scriptPart.parameterType.clear();
        scriptPart.raw.clear();
        if (scriptPart.value) {
            json.at("parameter_type").get_to(scriptPart.parameterType);
            json.at("raw").get_to(scriptPart.raw);
        }
    }

    void to_json(Json& json, const ScriptLine& scriptLine) {
        json = Json::object();
        json["type"] = scriptLine.type;
        json["internal_name"] = scriptLine.internalName;
        json["template_name"] = scriptLine.templateName;
        json["status"] = scriptLine.status;
        json["note"] = scriptLine.note;
        json["text"] = scriptLine.text;
        json["parts"] = scriptLine.scriptParts;
    }

    void from_json(const Json& json, ScriptLine& scriptLine) {
        json.at("type").get_to(scriptLine.type);
        json.at("internal_name").get_to(scriptLine.internalName);
        json.at("template_name").get_to(scriptLine.templateName);
        json.at("status").get_to(scriptLine.status);
        json.at("note").get_to(scriptLine.note);
        json.at("text").get_to(scriptLine.text);
        json.at("parts").get_to(scriptLine.scriptParts);
    }

    void to_json(Json& json, const ScriptSections& scriptSections) {
        json = Json::object();
        json["if"] = scriptSections.conditionBlocks;
        json["then"] = scriptSections.actions;
        json["else"] = scriptSections.falseActions;
    }

    void from_json(const Json& json, ScriptSections& scriptSections) {
        json.at("if").get_to(scriptSections.conditionBlocks);
        json.at("then").get_to(scriptSections.actions);
        json.at("else").get_to(scriptSections.falseActions);
    }

    void to_json(Json& json, const ScriptReference& scriptReference) {
        json = Json::object();
        json["id"] = scriptReference.id;
        json["name"] = scriptReference.name;
        json["label"] = scriptReference.label;
    }

    void from_json(const Json& json, ScriptReference& scriptReference) {
        json.at("id").get_to(scriptReference.id);
        json.at("name").get_to(scriptReference.name);
        json.at("label").get_to(scriptReference.label);
    }

    void to_json(Json& json, const GroupMembers& groupMembers) {
        json = Json::object();
        json["scripts"] = groupMembers.scriptReferences;
    }

    void from_json(const Json& json, GroupMembers& groupMembers) {
        json.at("scripts").get_to(groupMembers.scriptReferences);
    }

    void to_json(Json& json, const ScriptDetail& scriptDetail) {
        json = Json::object();
        json["id"] = scriptDetail.id;
        json["player_id"] = scriptDetail.playerId;
        json["group_id"] = scriptDetail.groupId;
        json["kind"] = scriptDetail.kind;
        json["name"] = scriptDetail.name;
        json["label"] = scriptDetail.label;
        json["comment"] = scriptDetail.comment;
        json["condition_comment"] = scriptDetail.conditionComment;
        json["action_comment"] = scriptDetail.actionComment;
        json["active"] = scriptDetail.active;
        json["one_shot"] = scriptDetail.oneShot;
        json["easy"] = scriptDetail.easy;
        json["normal"] = scriptDetail.normal;
        json["hard"] = scriptDetail.hard;
        json["subroutine"] = scriptDetail.subroutine;
        json["delay_seconds"] = scriptDetail.delaySeconds;
        json["problem"] = scriptDetail.problem;
        json["hints"] = scriptDetail.scriptHints;
        std::visit(
            [&json](const auto& sectionsOrMembers) {
                json.update(Json(sectionsOrMembers));
            },
            scriptDetail.content);
    }

    void from_json(const Json& json, ScriptDetail& scriptDetail) {
        json.at("id").get_to(scriptDetail.id);
        json.at("player_id").get_to(scriptDetail.playerId);
        json.at("group_id").get_to(scriptDetail.groupId);
        json.at("kind").get_to(scriptDetail.kind);
        json.at("name").get_to(scriptDetail.name);
        json.at("label").get_to(scriptDetail.label);
        json.at("comment").get_to(scriptDetail.comment);
        json.at("condition_comment").get_to(scriptDetail.conditionComment);
        json.at("action_comment").get_to(scriptDetail.actionComment);
        json.at("active").get_to(scriptDetail.active);
        json.at("one_shot").get_to(scriptDetail.oneShot);
        json.at("easy").get_to(scriptDetail.easy);
        json.at("normal").get_to(scriptDetail.normal);
        json.at("hard").get_to(scriptDetail.hard);
        json.at("subroutine").get_to(scriptDetail.subroutine);
        json.at("delay_seconds").get_to(scriptDetail.delaySeconds);
        json.at("problem").get_to(scriptDetail.problem);
        json.at("hints").get_to(scriptDetail.scriptHints);
        // A script has its sections ("if", "then", "else"), a group its scripts.
        if (json.contains("if")) {
            scriptDetail.content = json.get<ScriptSections>();
        } else {
            scriptDetail.content = json.get<GroupMembers>();
        }
    }
}
