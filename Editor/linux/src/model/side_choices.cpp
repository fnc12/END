#include "model/side_choices.h"

#include "model/editor_model.h"

#include <algorithm>

namespace end_editor::client {

    SideChoices::SideChoices(const EditorModel& editorModel) : editorModel(editorModel) {}

    std::vector<std::string> SideChoices::sides() const {
        std::vector<std::string> sides;
        const auto add = [&sides](const std::string& side) {
            if (!side.empty() && std::find(sides.begin(), sides.end(), side) == sides.end()) {
                sides.push_back(side);
            }
        };
        for (const auto& factionRow: this->editorModel.factions) {
            add(factionRow.side);
        }
        for (const auto& mapObjectRow: this->editorModel.mapScene.objects) {
            add(mapObjectRow.side);
        }
        return sides;
    }
}
