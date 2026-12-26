#include "views/map_side_filter.h"

#include "core/command_text.h"
#include "model/editor_model.h"
#include "model/side_choices.h"

#include <algorithm>
#include <utility>

namespace end_editor::client {

    MapSideFilter::MapSideFilter(EditorModel& editorModel) :
        Gtk::Box(Gtk::Orientation::HORIZONTAL, 4), editorModel(editorModel),
        sideChoice({{"All sides", ""}}, "", [this](std::string_view side) {
            this->editorModel.send(CommandText("view.side").argument(side).text());
        }) {
        this->sideChoice.set_name("map.sideShown");
        this->sideChoice.set_tooltip_text(
            "Show only the objects for one side (their For side) and the objects for every side");
        this->append(this->label);
        this->append(this->sideChoice);
    }

    void MapSideFilter::refresh(const ChangeSet& changeSet) {
        // What it shows changes with the side shown (map_editor), another map, and the objects' sides (an object's
        // objectForSide is written to its map_objects row).
        if (!changeSet.any({Change::editor, Change::map, Change::mapObjects})) {
            return;
        }
        const auto& sideShown = this->editorModel.mapEditorRow.sideShown;
        auto offered = SideChoices(this->editorModel).sides();
        if (!sideShown.empty() && std::find(offered.begin(), offered.end(), sideShown) == offered.end()) {
            offered.push_back(sideShown);
        }
        if (offered != this->sides) {
            this->sides = std::move(offered);
            std::vector<std::pair<std::string, std::string>> choices{{"All sides", ""}};
            for (const auto& side: this->sides) {
                choices.emplace_back(side, side);
            }
            this->sideChoice.setChoices(choices, sideShown);
        } else if (this->sideChoice.selectedValue() != sideShown) {
            this->sideChoice.select(sideShown);
        }
    }
}
