#pragma once

#include "model/editor_model.h"

#include <gtkmm/box.h>
#include <gtkmm/window.h>

namespace end_editor::client {

    // The Play settings: the local player's faction, color and start position, the AI opponents and the game app.
    // Shown in a pop-up of the header bar's settings button; every change is a play.* command the core keeps.
    class PlaySettingsView : public Gtk::Box {
      public:
        PlaySettingsView(EditorModel& editorModel, Gtk::Window& window);

        void refresh();

      private:
        void field(std::string_view label, Gtk::Widget& widget);

        void chooseApp();

        EditorModel& editorModel;
        Gtk::Window& window;
    };
}
