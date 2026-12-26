// The open map's properties in the store: its WorldInfo (map_world_info), its name in the game's map
// list (map_properties) and its map.str entries (map_strings). The edits are the map editor's
// (map.world_info.*, MapEditor) and the layer's (map.str.*, MapLayer); their "?" help is in
// editor_terms.
#include "editor_core.h"

#include "map_properties/editor_term_help.h"
#include "map_properties/map_list_namer.h"
#include "heights/height_help.h"
#include "passability/passability_help.h"
#include "textures/texture_help.h"
#include "new_map/new_map_help.h"

#include "end_triggers/trigger.h"

#include <array>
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
        for (auto& term: NewMapHelp().terms()) {
            this->storage->insert(std::move(term));
        }
        for (auto& term: HeightHelp().terms()) {
            this->storage->insert(std::move(term));
        }
        for (auto& term: TextureHelp().terms()) {
            this->storage->insert(std::move(term));
        }
        for (auto& term: PassabilityHelp().terms()) {
            this->storage->insert(std::move(term));
        }
    }

    int EditorCore::openMapStartPositions() const {
        if (!this->document) {
            return 0;
        }
        // Like mapStartPositions (the map cache's count), over the objects as they are now.
        std::array<bool, 9> starts{};
        for (const auto& entry: this->document->objects()) {
            if (entry.id != 0 && !entry.removed) {
                starts.at(std::size_t(startPositionOf(entry.object))) = true;
            }
        }
        int startPositions = 0;
        while (startPositions < 8 && starts.at(std::size_t(startPositions + 1))) {
            ++startPositions;
        }
        return startPositions;
    }

    void EditorCore::publishProperties() {
        using namespace sqlite_orm;
        this->storage->remove_all<MapWorldInfoRow>();
        this->storage->remove_all<MapStringEntryRow>();
        this->storage->remove_all<MapPropertiesRow>();
        this->publishSlotRules();
        if (!this->document) {
            return;
        }
        std::string mapName;
        int position = 0;
        for (const auto& value: this->document->worldInfo()) {
            if (value.key == "mapName") {
                mapName = std::string(value.text());
            }
            this->storage->insert(MapWorldInfoRow{0, position++, value.key, dictTypeName(value), value.toString()});
        }

        // The file the game would list: the saved .endmap, else the map as it was opened.
        std::string fileName;
        for (const auto& [path, savedPath]:
             this->storage->select(columns(&MapRow::path, &MapRow::savedPath), where(c(&MapRow::id) == 1), limit(1))) {
            fileName = std::filesystem::path(savedPath.empty() ? path : savedPath).filename().string();
        }
        const auto& strings = this->layer.state().strings;
        MapPropertiesRow propertiesRow;
        propertiesRow.mapName = mapName;
        propertiesRow.startPositions = this->openMapStartPositions();
        const auto listName =
            MapListNamer().name(mapName, strings, this->catalog.strings, fileName, propertiesRow.startPositions);
        propertiesRow.listName = listName.text;
        propertiesRow.listNameSource = listName.source;
        propertiesRow.purple = !mapName.empty();
        this->storage->replace(propertiesRow);

        position = 0;
        strings.forEach([&](const std::string& label, const std::string& text) {
            MapStringEntryRow row;
            row.position = position++;
            row.label = label;
            row.text = text;
            row.gameLabel = this->catalog.strings.find(label) != nullptr;
            if (ini::equalsNoCase(label, mapName)) {
                appendUse(row.usedBy, "map name");
            }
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
