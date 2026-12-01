// The open map's END triggers in the editor (END-TRIGGERS-DESIGN.md 12): the triggers.* commands,
// one undo step each through the map's LayerFiles, the checker on every change, the store the
// clients draw (map_trigger_*), and the agent server's answers about them.
#include "editor_core.h"

#include "game_launch.h"
#include "triggers/editor_map_names.h"
#include "triggers/map_predefined_defaults.h"
#include "triggers/trigger_publisher.h"

#include "end_triggers/checker.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace end_editor {

    namespace {
        std::string lower(std::string_view text) {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(), [](unsigned char character) {
                return char(std::tolower(character));
            });
            return result;
        }

        std::string quotedText(std::string_view text) {
            std::string result = "\"";
            for (const char character: text) {
                if (character == '"' || character == '\\') {
                    result += '\\';
                }
                result += character;
            }
            result += '"';
            return result;
        }
    }

    std::string EditorCore::accept(TriggerEdit&& command) {
        if (!this->hasMap()) {
            return this->refuse("error:no_map", "Open a map first: triggers belong to a map");
        }
        this->queueBeforeModelLoading(EditTriggers{std::move(command)});
        return "";
    }

    void EditorCore::runEditTriggers(TriggerEdit&& edit) {
        if (!this->document) {
            return;
        }
        const bool textApply = std::holds_alternative<SetTriggerText>(edit);
        std::string applied;
        if (const auto* setTriggerText = std::get_if<SetTriggerText>(&edit)) {
            applied = setTriggerText->name;
        }
        const MapPredefinedDefaults mapPredefinedDefaults(
            [this](std::string_view name) {
                return this->findObject(std::string(name));
            },
            etg::builtInFunctionTable());
        auto before = this->layer.state();
        const auto result = this->triggers.run(std::move(edit), mapPredefinedDefaults);
        const bool refused = !result.error.empty();
        const auto message = refused ? "error: " + result.error : result.done;
        if (!refused) {
            this->layer.setTriggers(this->triggers.text());
            // One step of the map's history: map.undo goes back to the exact text.
            this->document->recordLayer(std::move(before), this->layer.state(), result.done);
        }
        if (textApply) {
            this->writeTriggerApply(applied, !refused, etg::SourceSpan{}, refused ? result.error : "");
        }
        this->publishTriggers();
        this->editor.setNote(message, refused ? "error" : "info");
        this->updateMapEditState(message);
        this->publishEditor();
    }

    void EditorCore::writeTriggerApply(std::string_view triggerName,
                                       bool ok,
                                       const etg::SourceSpan& sourceSpan,
                                       std::string_view message) {
        MapTriggerApplyRow row;
        row.serial = ++this->triggerApplySerial;
        row.triggerName = std::string(triggerName);
        row.ok = ok;
        row.line = int(sourceSpan.line);
        row.column = int(sourceSpan.column);
        row.length = int(sourceSpan.length);
        row.message = std::string(message);
        this->storage->replace(row);
    }

    std::vector<etg::Error> EditorCore::checkTriggers() const {
        const EditorMapNames editorMapNames(
            this->document ? &this->document->map() : nullptr,
            [this](std::string_view name) {
                return this->findObject(std::string(name)) != nullptr;
            },
            &this->layer.state().strings,
            &this->catalog.strings);
        etg::CheckOptions checkOptions;
        checkOptions.mapNames = &editorMapNames;
        if (!this->userMapsFolder.empty() && isBaseGameUserMaps(this->userMapsFolder)) {
            checkOptions.game = etg::Game::generals;
        }
        const etg::Checker checker;
        return checker.check(this->triggers.triggerMap(), checkOptions);
    }

    std::vector<PredefinedVariableKey> EditorCore::predefinedVariableKeys() const {
        std::vector<PredefinedVariableKey> keys;
        std::set<std::string> seen;
        const auto add = [&](const std::string& name) {
            if (!seen.insert(name).second) {
                return;
            }
            const auto* objectInfo = this->findObject(name);
            if (!objectInfo || !objectInfo->depositAmount) {
                return;
            }
            PredefinedVariableKey key;
            key.name = "DepositAmount";
            key.reference = "DepositAmount[unit_type(" + quotedText(name) + ")]";
            key.label = name;
            key.defaultValue = *objectInfo->depositAmount;
            keys.push_back(std::move(key));
        };
        for (const auto& objectInfo: this->objectInfos) {
            if (objectInfo.depositAmount) {
                add(objectInfo.name);
            }
        }
        for (const auto& layerObject: this->layer.objects()) {
            add(layerObject.name);
        }
        return keys;
    }

    std::vector<TriggerPreset> EditorCore::triggerPresets() const {
        std::vector<TriggerPreset> presets;
        presets.push_back(TriggerPreset{"boolean", "true", "true"});
        presets.push_back(TriggerPreset{"boolean", "false", "false"});
        for (int number = 1; number <= 8; ++number) {
            presets.push_back(TriggerPreset{"player",
                                            "Player at start position " + std::to_string(number),
                                            "start_player(" + std::to_string(number) + ")"});
        }
        for (int number = 1; number <= 8; ++number) {
            presets.push_back(
                TriggerPreset{"player", "Player " + std::to_string(number), "player(" + std::to_string(number) + ")"});
        }
        presets.push_back(TriggerPreset{"unit_type", "Every type with an oil income", "unit_type(\"\")"});
        for (const auto& key: this->predefinedVariableKeys()) {
            presets.push_back(TriggerPreset{"unit_type", key.label, "unit_type(" + quotedText(key.label) + ")"});
        }
        if (this->document) {
            std::set<std::string> areas;
            for (const auto& polygon: this->document->map().polygons) {
                if (!polygon.name.empty() && areas.insert(polygon.name).second) {
                    presets.push_back(TriggerPreset{"area", polygon.name, "area(" + quotedText(polygon.name) + ")"});
                }
            }
        }
        this->layer.state().strings.forEach([&](std::string_view label, std::string_view) {
            presets.push_back(TriggerPreset{"text", std::string(label), "label(" + quotedText(label) + ")"});
        });
        for (const auto& entry: this->triggers.triggerMap().triggers) {
            if (const auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&entry)) {
                presets.push_back(
                    TriggerPreset{"trigger", trigger->node.name, "trigger(" + quotedText(trigger->node.name) + ")"});
            }
        }
        return presets;
    }

    void EditorCore::publishTriggers() {
        const TriggerPublisher triggerPublisher(*this->storage, etg::builtInFunctionTable());
        if (!this->document) {
            triggerPublisher.clear();
            this->triggerErrorCount = 0;
            return;
        }
        this->triggerErrorCount = triggerPublisher.publish(this->triggers,
                                                           this->checkTriggers(),
                                                           this->predefinedVariableKeys(),
                                                           this->triggerPresets());
        using namespace sqlite_orm;
        this->storage->update_all(
            set(c(&MapRow::triggerRevision) = ++this->revision, c(&MapRow::triggerErrors) = this->triggerErrorCount),
            where(c(&MapRow::id) == 1));
    }

    void EditorCore::writeTriggers(JsonWriter& json) {
        using namespace sqlite_orm;
        json.key("categories").beginArray();
        for (const auto& row:
             this->storage->iterate<MapTriggerCategoryRow>(order_by(&MapTriggerCategoryRow::position))) {
            json.beginObject()
                .field("name", row.name)
                .field("triggers", row.triggerCount)
                .field("purple", row.purple)
                .endObject();
        }
        json.endArray();
        json.key("triggers").beginArray();
        for (const auto& row: this->storage->iterate<MapTriggerRow>(order_by(&MapTriggerRow::position))) {
            json.beginObject()
                .field("name", row.name)
                .field("category", row.category)
                .field("enabled", row.enabled)
                .field("initially_on", row.initiallyOn)
                .field("comment", row.comment)
                .field("events", row.eventCount)
                .field("conditions", row.conditionCount)
                .field("actions", row.actionCount)
                .field("errors", row.errorCount)
                .field("purple", row.purple)
                .endObject();
        }
        json.endArray();
        json.key("variables").beginArray();
        for (const auto& row:
             this->storage->iterate<MapTriggerVariableRow>(order_by(&MapTriggerVariableRow::position))) {
            json.beginObject()
                .field("name", row.name)
                .field("type", row.type)
                .field("initial_value", row.initialValue)
                .field("error", row.error)
                .field("purple", row.purple)
                .endObject();
        }
        json.endArray();
        json.key("predefined").beginArray();
        for (const auto& row:
             this->storage->iterate<MapPredefinedVariableRow>(order_by(&MapPredefinedVariableRow::id))) {
            json.beginObject()
                .field("reference", row.reference)
                .field("label", row.label)
                .field("default_value", row.defaultValue)
                .field("initial_value", row.initialValue)
                .field("error", row.error)
                .field("purple", row.purple)
                .endObject();
        }
        json.endArray();
        json.key("errors").beginArray();
        for (const auto& row: this->storage->iterate<MapTriggerErrorRow>(order_by(&MapTriggerErrorRow::id))) {
            json.beginObject()
                .field("subject", row.subject)
                .field("line_path", row.linePath)
                .field("line", row.line)
                .field("column", row.column)
                .field("message", row.message)
                .endObject();
        }
        json.endArray();
    }

    bool EditorCore::writeTrigger(JsonWriter& json, std::string_view name) {
        using namespace sqlite_orm;
        const auto found =
            this->storage->get_all<MapTriggerRow>(where(c(&MapTriggerRow::name) == std::string(name)), limit(1));
        if (found.empty()) {
            return false;
        }
        const auto& trigger = found.front();
        json.field("name", trigger.name)
            .field("category", trigger.category)
            .field("enabled", trigger.enabled)
            .field("initially_on", trigger.initiallyOn)
            .field("comment", trigger.comment)
            .field("text", trigger.text)
            .field("errors", trigger.errorCount);
        json.key("lines").beginArray();
        for (const auto& line:
             this->storage->iterate<MapTriggerLineRow>(where(c(&MapTriggerLineRow::triggerId) == trigger.id),
                                                       order_by(&MapTriggerLineRow::position))) {
            json.beginObject()
                .field("kind", line.kind)
                .field("section", line.section)
                .field("path", line.path)
                .field("depth", line.depth)
                .field("enabled", line.enabled)
                .field("text", line.text)
                .field("phrase", line.phrase)
                .field("error", line.error);
            json.key("parts").beginArray();
            for (const auto& part:
                 this->storage->iterate<MapTriggerPartRow>(where(c(&MapTriggerPartRow::lineId) == line.id),
                                                           order_by(&MapTriggerPartRow::position))) {
                json.beginObject().field("text", part.text);
                if (!part.path.empty()) {
                    json.field("path", part.path)
                        .field("type", part.valueType)
                        .field("slot", part.slot)
                        .field("text_form", part.textForm);
                }
                json.endObject();
            }
            json.endArray().endObject();
        }
        json.endArray();
        json.key("error_list").beginArray();
        for (const auto& row:
             this->storage->iterate<MapTriggerErrorRow>(where(c(&MapTriggerErrorRow::triggerId) == trigger.id),
                                                        order_by(&MapTriggerErrorRow::id))) {
            json.beginObject()
                .field("line_path", row.linePath)
                .field("line", row.line)
                .field("column", row.column)
                .field("length", row.length)
                .field("message", row.message)
                .endObject();
        }
        json.endArray();
        return true;
    }

    void EditorCore::writeTriggerFunctions(JsonWriter& json, std::string_view search) {
        using namespace sqlite_orm;
        const auto needle = lower(search);
        json.key("functions").beginArray();
        for (const auto& row: this->storage->iterate<TriggerFunctionRow>(order_by(&TriggerFunctionRow::id))) {
            // The phrase too: it is what a line reads ("Every 5 seconds of game time").
            if (!needle.empty() &&
                lower(row.functionId + " " + row.name + " " + row.category + " " + row.phrase + " " + row.hint)
                        .find(needle) == std::string::npos) {
                continue;
            }
            json.beginObject()
                .field("id", row.functionId)
                .field("kind", row.kind)
                .field("category", row.category)
                .field("name", row.name)
                .field("phrase", row.phrase)
                .field("hint", row.hint)
                .key("parameters")
                .beginArray();
            // The store keeps the types comma separated; the answer is a list of them.
            for (std::string_view types = row.parameterTypes; !types.empty();) {
                const auto comma = types.find(',');
                json.value(types.substr(0, comma));
                if (comma == std::string_view::npos) {
                    break;
                }
                types.remove_prefix(comma + 1);
            }
            json.endArray().field("returns", row.returnType).field("default", row.defaultText).endObject();
        }
        json.endArray();
    }
}
