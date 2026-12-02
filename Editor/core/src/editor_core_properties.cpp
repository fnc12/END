// The open map's map.str entries in the store (map_strings). The edits are the layer's (map.str.*,
// MapLayer); the "?" help is in editor_terms.
#include "editor_core.h"

#include "map_properties/editor_term_help.h"

#include "end_triggers/trigger.h"

#include <filesystem>

namespace end_editor {

    namespace {
        void appendUse(std::string& usedBy, std::string_view use) {
            if (!usedBy.empty()) {
                usedBy += ", ";
            }
            usedBy += use;
        }
    }

    void EditorCore::writeEditorTerms() {
        this->storage->remove_all<EditorTermRow>();
        for (auto& term: EditorTermHelp().terms()) {
            this->storage->insert(std::move(term));
        }
    }

    void EditorCore::publishProperties() {
        using namespace sqlite_orm;
        this->storage->remove_all<MapStringEntryRow>();
        if (!this->document) {
            return;
        }
        const auto& strings = this->layer.state().strings;
        int position = 0;
        strings.forEach([&](const std::string& label, const std::string& text) {
            MapStringEntryRow row;
            row.position = position++;
            row.label = label;
            row.text = text;
            row.gameLabel = this->catalog.strings.find(label) != nullptr;
            for (const auto& object: this->layer.objects()) {
                if (ini::equalsNoCase(object.info.displayName, label)) {
                    appendUse(row.usedBy, "DisplayName of " + object.name);
                }
            }
            const auto needle = "label(\"" + label + "\")";
            for (const auto& entry: this->triggers.triggerMap().triggers) {
                if (const auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&entry);
                    trigger && this->triggers.triggerText(trigger->node).find(needle) != std::string::npos) {
                    appendUse(row.usedBy, "trigger " + trigger->node.name);
                }
            }
            this->storage->insert(row);
        });
        this->storage->update_all(set(c(&MapRow::propertiesRevision) = ++this->revision), where(c(&MapRow::id) == 1));
    }
}
