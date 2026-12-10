#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"

#include <gtkmm/box.h>

#include <string>

namespace end_editor::client {

    // The selection: one object with every field, or several with what they share. Every change is a selection.*
    // command; the core applies it to all of them as one undo step.
    class Inspector : public Gtk::Box {
      public:
        explicit Inspector(EditorModel& editorModel);

        void refresh(const ChangeSet& changeSet);

      private:
        void field(std::string_view label, Gtk::Widget& widget);

        EditorModel& editorModel;
        std::string newKey;
        std::string newType = "string";
        std::string newValue;
    };
}
