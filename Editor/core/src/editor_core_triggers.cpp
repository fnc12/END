// The open map's END triggers in the editor (END-TRIGGERS-DESIGN.md 12): the triggers.* commands,
// one undo step each through the map's LayerFiles, the checker on every change, the store the
// clients draw (map_trigger_*).
#include "editor_core.h"

#include "game_launch.h"
#include "triggers/editor_map_names.h"
#include "triggers/map_predefined_defaults.h"
#include "triggers/trigger_publisher.h"

#include "end_triggers/checker.h"
#include "end_triggers/death_type_names.h"
#include "end_triggers/difficulty_names.h"
#include "end_triggers/kind_of_names.h"
#include "end_triggers/object_status_names.h"
#include "end_triggers/radar_event_type_names.h"

#include <algorithm>
#include <set>

namespace end_editor {

    namespace {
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
        if (!refused) {
            this->publishProperties();  // which triggers use a map string
        }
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
            this->document.get(),
            [this](std::string_view name) {
                return this->findObject(std::string(name)) != nullptr;
            },
            &this->layer.state().strings,
            &this->catalog.strings,
            this->playableFactions);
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
            key.reference = "DepositAmount[object_type(" + quotedText(name) + ")]";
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
        // No object, then the placed objects of the map that have a name (object_named's names).
        presets.push_back(TriggerPreset{"object", "No object", "no_object()"});
        if (this->document) {
            std::set<std::string> objectNames;
            for (const MapDocument::Object& documentObject: this->document->objects()) {
                if (documentObject.id == 0 || documentObject.removed) {
                    continue;
                }
                const DictValue* objectName = findDictValue(documentObject.object.properties, "objectName");
                if (!objectName) {
                    continue;
                }
                const std::string name(objectName->text());
                if (!name.empty() && objectNames.insert(name).second) {
                    presets.push_back(TriggerPreset{"object", name, "object_named(" + quotedText(name) + ")"});
                }
            }
        }
        // No position, then the waypoints of the map (waypoint's names).
        presets.push_back(TriggerPreset{"position", "No position", "no_position()"});
        if (this->document) {
            std::set<std::string> waypointNames;
            for (const MapDocument::Object& documentObject: this->document->objects()) {
                if (documentObject.id == 0 || documentObject.removed ||
                    documentObject.object.templateName != waypointTemplate) {
                    continue;
                }
                const DictValue* waypointName = findDictValue(documentObject.object.properties, "waypointName");
                if (!waypointName) {
                    continue;
                }
                const std::string name(waypointName->text());
                if (!name.empty() && waypointNames.insert(name).second) {
                    presets.push_back(TriggerPreset{"position", name, "waypoint(" + quotedText(name) + ")"});
                }
            }
        }
        presets.push_back(TriggerPreset{"object_type", "Every type with an oil income", "object_type(\"\")"});
        for (const auto& key: this->predefinedVariableKeys()) {
            presets.push_back(TriggerPreset{"object_type", key.label, "object_type(" + quotedText(key.label) + ")"});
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
        // The engine's enumerations, every name in the engine's order, as the engine writes them.
        for (const std::string_view name: etg::kindOfNames) {
            presets.push_back(TriggerPreset{"kind_of", std::string(name), "kind_of(" + quotedText(name) + ")"});
        }
        for (const std::string_view name: etg::objectStatusNames) {
            presets.push_back(
                TriggerPreset{"object_status", std::string(name), "object_status(" + quotedText(name) + ")"});
        }
        for (const std::string_view name: etg::deathTypeNames) {
            presets.push_back(TriggerPreset{"death_type", std::string(name), "death_type(" + quotedText(name) + ")"});
        }
        for (const std::string_view name: etg::radarEventTypeNames) {
            presets.push_back(
                TriggerPreset{"radar_event_type", std::string(name), "radar_event_type(" + quotedText(name) + ")"});
        }
        for (const std::string_view name: etg::difficultyNames) {
            presets.push_back(TriggerPreset{"difficulty", std::string(name), "difficulty(" + quotedText(name) + ")"});
        }
        // The sides of the game's playable factions (PlayerTemplate.ini), each once, in the file's order.
        std::set<std::string> sides;
        for (const Faction& faction: this->playableFactions) {
            if (!faction.side.empty() && sides.insert(faction.side).second) {
                presets.push_back(TriggerPreset{"side", faction.side, "side(" + quotedText(faction.side) + ")"});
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
                                                           this->triggerPresets(),
                                                           this->playTriggerErrors);
        using namespace sqlite_orm;
        this->storage->update_all(
            set(c(&MapRow::triggerRevision) = ++this->revision, c(&MapRow::triggerErrors) = this->triggerErrorCount),
            where(c(&MapRow::id) == 1));
    }
}
