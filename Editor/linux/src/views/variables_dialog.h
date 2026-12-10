#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"

#include <gtkmm/box.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/window.h>

#include <string>

namespace end_editor::client {

    // The map's variables and the predefined variables with their keys, the game's value and this map's start value;
    // purple where it differs from its default. Filled again while it is open.
    class VariablesDialog : public Gtk::Window {
      public:
        VariablesDialog(Gtk::Window& parent, EditorModel& editorModel);

        ~VariablesDialog() override;

      private:
        void fill();

        EditorModel& editorModel;
        Gtk::ScrolledWindow scroll;
        Gtk::Box content{Gtk::Orientation::VERTICAL, 6};
        sigc::connection connection;
        std::string name;
        std::string type = "integer";
        std::string initial = "0";
    };
}
