#pragma once

#include "model/change_set.h"
#include "views/choice_drop_down.h"

#include <gtkmm/box.h>
#include <gtkmm/label.h>

#include <string>
#include <vector>

namespace end_editor::client {

    class EditorModel;

    // The "Side" drop-down under the map: the core's side filter (view.side, map_editor.side_shown). It shows the
    // objects for one side and those for every side; the core hides the others, and they are neither drawn nor
    // picked.
    class MapSideFilter : public Gtk::Box {
      public:
        explicit MapSideFilter(EditorModel& editorModel);

        // Shows the store's side_shown, and offers the sides of the factions and of the map's objects (and the side
        // shown, when none of them is it).
        void refresh(const ChangeSet& changeSet);

      private:
        EditorModel& editorModel;
        Gtk::Label label{"Side"};
        ChoiceDropDown sideChoice;
        // The sides the drop-down offers after "All sides".
        std::vector<std::string> sides;
    };
}
