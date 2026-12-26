#pragma once

#include <gtkmm/box.h>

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

        // All sides, then the sides offered; it shows the store's side_shown. Made again only when the side shown or
        // the sides offered change.
        void refresh();

      private:
        EditorModel& editorModel;
        // The sides offered, then the side shown, the drop-down was made for.
        std::vector<std::string> shows;
    };
}
