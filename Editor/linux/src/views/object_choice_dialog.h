#pragma once

#include "model/editor_model.h"

#include <gtkmm/box.h>
#include <gtkmm/listbox.h>
#include <gtkmm/searchentry.h>
#include <gtkmm/window.h>

#include <functional>
#include <string>
#include <string_view>

namespace end_editor::client {

    // Picks an object of the game or the open map (searchable). With `withButtons` it then picks one of the chosen
    // object's command buttons (an ability to copy): `chosen` gets the object and the button ("" without).
    class ObjectChoiceDialog : public Gtk::Window {
      public:
        using Chosen = std::function<void(std::string_view object, std::string_view button)>;

        ObjectChoiceDialog(Gtk::Window& parent,
                           EditorModel& editorModel,
                           std::string_view title,
                           bool withButtons,
                           Chosen chosen);

        Gtk::SearchEntry& search();

        Gtk::ListBox& objects();

        Gtk::ListBox& buttons();

        void accept();

      private:
        void fill();

        void fillButtons();

        EditorModel& editorModel;
        bool withButtons = false;
        Chosen chosen;
        Gtk::Box content{Gtk::Orientation::VERTICAL, 6};
        Gtk::SearchEntry searchEntry;
        Gtk::ListBox objectList;
        Gtk::ListBox buttonList;
    };
}
