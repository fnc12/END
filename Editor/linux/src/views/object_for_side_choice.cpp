#include "views/object_for_side_choice.h"

#include "core/command_text.h"
#include "model/editor_model.h"
#include "model/side_choices.h"
#include "views/choice_drop_down.h"

#include <algorithm>
#include <string>
#include <utility>

namespace end_editor::client {

    ObjectForSideChoice::ObjectForSideChoice(EditorModel& editorModel,
                                             const std::vector<const MapObjectRow*>& objects) :
        editorModel(editorModel) {
        const auto& first = *objects.at(0);
        const bool sameSide = std::all_of(objects.begin(), objects.end(), [&first](const auto* object) {
            return object->side == first.side;
        });
        std::vector<std::pair<std::string, std::string>> sides;
        if (!sameSide) {
            sides.emplace_back("Several", severalSides);
        }
        sides.emplace_back("Every side", "");
        for (const auto& side: SideChoices(this->editorModel).sides()) {
            sides.emplace_back(side, side);
        }
        auto* forSide = Gtk::make_managed<ChoiceDropDown>(
            sides,
            sameSide ? std::string_view(first.side) : severalSides,
            [this](std::string_view side) {
                if (side.empty()) {
                    this->editorModel.send(CommandText("selection.unset").argument("objectForSide").text());
                } else if (side != severalSides) {
                    this->editorModel.send(CommandText("selection.property")
                                               .argument("objectForSide")
                                               .argument("string")
                                               .argument(side)
                                               .text());
                }
            });
        forSide->set_name("inspector.forSide");
        forSide->set_tooltip_text("An object of a start position is made in the game only when the player who starts "
                                  "there is of this side; Every side: always");
        forSide->set_hexpand(true);
        this->append(*forSide);
    }
}
