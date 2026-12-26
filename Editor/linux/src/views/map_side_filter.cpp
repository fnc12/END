#include "views/map_side_filter.h"

#include "core/command_text.h"
#include "model/editor_model.h"
#include "model/side_choices.h"
#include "views/choice_drop_down.h"

#include <gtkmm/label.h>

#include <algorithm>
#include <utility>

namespace end_editor::client {

    MapSideFilter::MapSideFilter(EditorModel& editorModel) :
        Gtk::Box(Gtk::Orientation::HORIZONTAL, 4), editorModel(editorModel) {}

    void MapSideFilter::refresh() {
        const auto& sideShown = this->editorModel.mapEditorRow.sideShown;
        auto sides = SideChoices(this->editorModel).sides();
        if (!sideShown.empty() && std::find(sides.begin(), sides.end(), sideShown) == sides.end()) {
            sides.push_back(sideShown);
        }
        auto shows = sides;
        shows.push_back(sideShown);
        if (shows == this->shows) {
            return;
        }
        this->shows = std::move(shows);
        while (auto* child = this->get_first_child()) {
            this->remove(*child);
        }
        std::vector<std::pair<std::string, std::string>> choices{{"All sides", ""}};
        for (const auto& side: sides) {
            choices.emplace_back(side, side);
        }
        this->append(*Gtk::make_managed<Gtk::Label>("Side"));
        auto* dropDown = Gtk::make_managed<ChoiceDropDown>(choices, sideShown, [this](std::string_view side) {
            this->editorModel.send(CommandText("view.side").argument(side).text());
        });
        dropDown->set_name("map.sideShown");
        dropDown->set_tooltip_text(
            "Show only the objects for one side (their For side) and the objects for every side");
        this->append(*dropDown);
    }
}
