#pragma once

#include "storage.h"

#include <gtkmm/box.h>

#include <string_view>
#include <vector>

namespace end_editor::client {

    class EditorModel;

    // The inspector's "For side" drop-down: the selected objects' objectForSide property. An object of a start
    // position is made in the game only for a player of that side; "Every side" removes the property.
    class ObjectForSideChoice : public Gtk::Box {
      public:
        // objects: the selection, at least one.
        ObjectForSideChoice(EditorModel& editorModel, const std::vector<const MapObjectRow*>& objects);

      private:
        // The drop-down's value when the selected objects are for different sides.
        static constexpr std::string_view severalSides = "\x01several";

        EditorModel& editorModel;
    };
}
